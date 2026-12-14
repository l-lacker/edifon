// The DLL driver. Everything here follows docs/spec/engine-dll-api.md; section numbers in the comments refer to it.
#include "engine/core.h"

#include <windows.h>

#include <tlhelp32.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "engine/consent.h"
#include "engine/setup.h"
#include "engine/sha256.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/win32_util.h"

namespace edifon::engine {

const char* chipName(Chip chip) { return chip == Chip::Ma7 ? "ma7" : "ma5"; }

bool chipFromName(const std::string& name, Chip* chip) {
    if (name == "ma5") { *chip = Chip::Ma5; return true; }
    if (name == "ma7") { *chip = Chip::Ma7; return true; }
    return false;
}

namespace {

// Every export of the DLLs is __cdecl and takes 32-bit integers or pointers (spec 1.2), so one variadic type calls
// them all with the same stack layout.
typedef int(__cdecl* AnyFn)(...);
typedef void(__cdecl* PumpFn)();

// ---- the pump (spec 2.4) ---------------------------------------------------------------------------------------

// A byte pattern; 0x100 is a wildcard, -1 ends it.
const short kWorkerLoop[] = {0x8B, 0x46, 0x08, 0x6A, 0x14, 0x50, 0xFF, 0xD7, 0x3D, 0x02, 0x01, 0x00, 0x00, 0x74, 0x0D,
                             0x8B, 0x4E, 0x08, 0x51, 0xFF, 0xD3, 0xE8, -1};
const short kPump5[] = {0xA1, 0x100, 0x100, 0x100, 0x100, 0x85, 0xC0, 0x56, 0x7E, 0x100, 0xBE, 0x100, 0x100, 0x100,
                        0x100, 0x8B, 0x46, 0xFC, 0xC1, 0xE0, 0x04, 0x8B, 0x80, -1};
const short kPump5b[] = {0xA1, 0x100, 0x100, 0x100, 0x100, 0x85, 0xC0, 0x56, 0x7E, 0x100, 0xBE, 0x100, 0x100, 0x100,
                         0x100, 0x90, 0x8B, 0x46, 0xFC, 0xC1, 0xE0, 0x04, 0x8B, 0x80, -1};
const short kPump7[] = {0x68, 0x100, 0x100, 0x100, 0x100, 0xFF, 0x15, 0x100, 0x100, 0x100, 0x100, 0xA1, 0x100, 0x100,
                        0x100, 0x100, 0x85, 0xC0, 0x7E, 0x100, 0x56, 0xBE, -1};

// The RVA of the one place in the executable sections where the pattern occurs; 0 when it is absent or ambiguous.
unsigned findPattern(const unsigned char* base, const short* sig) {
    const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)base;
    const IMAGE_NT_HEADERS32* nt = (const IMAGE_NT_HEADERS32*)(base + dos->e_lfanew);
    const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    unsigned len = 0, hits = 0, hit = 0;
    while (sig[len] >= 0) len++;
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
        if (!(s->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const unsigned char* p = base + s->VirtualAddress;
        const unsigned size = s->Misc.VirtualSize;
        for (unsigned at = 0; at + len <= size; at++) {
            unsigned k = 0;
            while (k < len && (sig[k] == 0x100 || p[at + k] == (unsigned char)sig[k])) k++;
            if (k == len) {
                hits++;
                hit = s->VirtualAddress + at;
            }
        }
    }
    return hits == 1 ? hit : 0;
}

unsigned findPump(const unsigned char* base, Chip chip) {
    const unsigned loop = findPattern(base, kWorkerLoop);
    if (loop != 0) {
        std::int32_t rel;
        std::memcpy(&rel, base + loop + 22, 4);
        return (unsigned)((std::int32_t)loop + 21 + 5 + rel);
    }
    if (chip == Chip::Ma7) return findPattern(base, kPump7);
    const unsigned r = findPattern(base, kPump5);
    return r != 0 ? r : findPattern(base, kPump5b);
}

// ---- the SetEvent guard (spec 2.3) -----------------------------------------------------------------------------

void* patchImport(void* module, const char* dll, const char* name, void* hook) {
    unsigned char* base = (unsigned char*)module;
    IMAGE_NT_HEADERS32* nt = (IMAGE_NT_HEADERS32*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY* dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dd->VirtualAddress) return nullptr;
    for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dd->VirtualAddress); d->Name; d++) {
        if (lstrcmpiA((const char*)(base + d->Name), dll) != 0) continue;
        IMAGE_THUNK_DATA32* names = (IMAGE_THUNK_DATA32*)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        IMAGE_THUNK_DATA32* addrs = (IMAGE_THUNK_DATA32*)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, addrs++) {
            if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal)) continue;
            if (std::strcmp((const char*)((IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData))->Name, name) != 0) continue;
            DWORD old;
            void* original = (void*)(std::uintptr_t)addrs->u1.Function;
            if (!VirtualProtect(&addrs->u1.Function, 4, PAGE_READWRITE, &old)) return nullptr;
            addrs->u1.Function = (DWORD)(std::uintptr_t)hook;
            VirtualProtect(&addrs->u1.Function, 4, old, &old);
            return original;
        }
    }
    return nullptr;
}

// The middleware's worker thread runs the pump too when the chip's interrupt sets its event inside Generate; on
// builds before 2.1.0.1 the two race on a queue without a lock. While Generate runs on the rendering thread, the
// middleware's SetEvent calls are swallowed, so the worker never wakes and the pump runs only where we call it.
volatile DWORD g_generateThread = 0;
BOOL(WINAPI* g_realSetEvent)(HANDLE) = nullptr;
volatile LONG g_swallowed = 0;

BOOL WINAPI guardedSetEvent(HANDLE e) {
    if (g_generateThread == GetCurrentThreadId()) {
        InterlockedIncrement(&g_swallowed);
        return TRUE;
    }
    return g_realSetEvent(e);
}

// ---- files -----------------------------------------------------------------------------------------------------

std::string fileVersion(const std::wstring& path) { return fileVersionOf(path); }  // version.dll from the system folder

// MaSound_SetEmuPath takes a path in the ANSI code page. A folder whose name that code page cannot spell is given by
// its short (8.3) name.
bool ansiPath(const std::wstring& wide, std::string* out) {
    BOOL lossy = FALSE;
    int n = WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, nullptr, 0, nullptr, &lossy);
    if (n > 0 && !lossy) {
        std::string s((std::size_t)n, '\0');
        WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, &s[0], n, nullptr, nullptr);
        s.resize((std::size_t)n - 1);
        *out = s;
        return true;
    }
    wchar_t shortPath[MAX_PATH];
    const DWORD m = GetShortPathNameW(wide.c_str(), shortPath, MAX_PATH);
    if (m == 0 || m >= MAX_PATH) return false;
    lossy = FALSE;
    n = WideCharToMultiByte(CP_ACP, 0, shortPath, -1, nullptr, 0, nullptr, &lossy);
    if (n <= 0 || lossy) return false;
    std::string s((std::size_t)n, '\0');
    WideCharToMultiByte(CP_ACP, 0, shortPath, -1, &s[0], n, nullptr, nullptr);
    s.resize((std::size_t)n - 1);
    *out = s;
    return true;
}

// Mapi_Melody_Control commands for an SMF on the MA-7 (polyfon docs/engine.md, measured there).
const std::uint32_t kMelState = 0x00100006u, kMelLength = 0x10100005u, kMelTempo = 0x11110029u, kMelPosition = 0x1111002bu,
                    kMelVolume = 0x1111002cu, kMelKey = 0x11110030u, kMelRepeat = 0x11110034u;

}  // namespace

struct Core::Impl {
    Chip chip = Chip::Ma5;
    bool open = false;
    std::string folder;
    OpenOptions options;
    std::vector<DllInfo> dlls;
    // the DLL files, open from before they are hashed until the process ends: nobody can write, replace or rename
    // them between the hash and the load (the folder cannot be renamed either while a file in it is open)
    std::vector<HANDLE> dllFiles;
    void releaseFiles() {
        for (HANDLE h : dllFiles) CloseHandle(h);
        dllFiles.clear();
    }
    HMODULE smw = nullptr;
    unsigned pumpRva = 0;
    PumpFn pump = nullptr;

    AnyFn emuInit = nullptr, emuTerm = nullptr, generate = nullptr, getInfo = nullptr, init = nullptr, term = nullptr,
          devctl = nullptr, create = nullptr, loadFn = nullptr, openFn = nullptr, control = nullptr, standby = nullptr,
          seekFn = nullptr, startFn = nullptr, stopFn = nullptr, closeFn = nullptr, unloadFn = nullptr, del = nullptr,
          setEmuPath = nullptr;
    // the phrase interface of the MA-5 middleware (spec 13.2), all cdecl; optional: a build without it still opens
    AnyFn phInit = nullptr, phTerm = nullptr, phSetEv = nullptr, phSetData = nullptr, phPlay = nullptr, phStop = nullptr,
          phSeek = nullptr, phRemove = nullptr, phStatus = nullptr, phPosition = nullptr, phLength = nullptr, phSetVolume = nullptr,
          phSetPanpot = nullptr, phChecker = nullptr;
    bool phrase = false;          // the loaded file is a SMAF Phrase, played through Phrase_*
    bool phraseReady = false;     // Phrase_Initialize was called since the emulator was initialised
    AnyFn mapiInit = nullptr, mapiTerm = nullptr, melLoad = nullptr, melOpenArgInit = nullptr, melOpen = nullptr,
          melControl = nullptr, melStandby = nullptr, melStart = nullptr, melStop = nullptr, melClose = nullptr,
          melUnload = nullptr;

    bool booted = false;
    bool dirty = false;     // something was loaded or played since the emulator was initialised
    bool loaded = false;
    bool midi = false;      // the loaded file is an SMF
    bool live = false;
    int func = 1, fid = 1, mel = 0;
    int passes = 1;
    int pendingPosition = 0;
    bool started = false;
    std::vector<std::uint8_t> data;

    unsigned char storage[4096];
    std::uint32_t cfg[16];
    int vars[4];
    unsigned char melArg[64];
    std::vector<std::int32_t> bufL, bufR;  // big enough for the 32-bit samples of the MA-7
    void* bufs[2];

    int ctl(int number, void* param) { return control(func, fid, number, param, 0); }
    int ctlValue(int number, int value) {
        vars[0] = value;
        vars[1] = 0;
        return control(func, fid, number, vars, 0);
    }
    int melCtl(std::uint32_t cmd, int value) {
        vars[0] = value;
        vars[1] = 0;
        return melControl(mel, cmd, vars);
    }

    bool resolve(std::string* error);
    bool boot(std::string* error);
    void terminate();
    void closeSequence();
};

bool Core::Impl::resolve(std::string* error) {
    int missing = 0;
    std::string names;
    auto sym = [&](const char* name) -> AnyFn {
        AnyFn f = (AnyFn)GetProcAddress(smw, name);
        if (f == nullptr) {
            missing++;
            names += std::string(names.empty() ? "" : ", ") + name;
        }
        return f;
    };
    init = sym("MaSound_Initialize");
    term = sym("MaSound_Terminate");
    devctl = sym("MaSound_DeviceControl");
    create = sym("MaSound_Create");
    loadFn = sym("MaSound_Load");
    openFn = sym("MaSound_Open");
    control = sym("MaSound_Control");
    standby = sym("MaSound_Standby");
    seekFn = sym("MaSound_Seek");
    startFn = sym("MaSound_Start");
    stopFn = sym("MaSound_Stop");
    closeFn = sym("MaSound_Close");
    unloadFn = sym("MaSound_Unload");
    del = sym("MaSound_Delete");
    if (chip == Chip::Ma7) {
        emuInit = sym("Mapi_EmuInitialize");
        emuTerm = sym("Mapi_EmuTerminate");
        generate = sym("Mapi_EmuGenerate");
        getInfo = sym("Mapi_EmuGetInfo");
        mapiInit = sym("Mapi_Initialize");
        mapiTerm = sym("Mapi_Terminate");
        melLoad = sym("Mapi_Melody_Load");
        melOpenArgInit = sym("Mapi_Melody_OpenArgInit");
        melOpen = sym("Mapi_Melody_Open");
        melControl = sym("Mapi_Melody_Control");
        melStandby = sym("Mapi_Melody_Standby");
        melStart = sym("Mapi_Melody_Start");
        melStop = sym("Mapi_Melody_Stop");
        melClose = sym("Mapi_Melody_Close");
        melUnload = sym("Mapi_Melody_Unload");
    } else {
        emuInit = sym("MaSound_EmuInitialize");
        emuTerm = sym("MaSound_EmuTerminate");
        generate = sym("MaSound_Generate");
        getInfo = sym("MaSound_GetEmuInfo");
        setEmuPath = sym("MaSound_SetEmuPath");
    }
    if (chip == Chip::Ma5) {
        auto optional = [&](const char* name) { return (AnyFn)GetProcAddress(smw, name); };
        phInit = optional("Phrase_Initialize");
        phTerm = optional("Phrase_Terminate");
        phSetEv = optional("Phrase_SetEvHandler");
        phSetData = optional("Phrase_SetData");
        phPlay = optional("Phrase_Play");
        phStop = optional("Phrase_Stop");
        phSeek = optional("Phrase_Seek");
        phRemove = optional("Phrase_RemoveData");
        phStatus = optional("Phrase_GetStatus");
        phPosition = optional("Phrase_GetPosition");
        phLength = optional("Phrase_GetLength");
        phSetVolume = optional("Phrase_SetVolume");
        phSetPanpot = optional("Phrase_SetPanpot");
        phChecker = optional("malib_smafphrase_checker");
    }
    if (missing > 0 && error) *error = "the middleware DLL lacks " + names;
    return missing == 0;
}

namespace {

// The phrase sequencer's events (spec 13.2): struct event { int ch; int mode; }; mode -1 at the end of the last
// pass, -2 at the end of a pass that repeats, 0..15 the user events. Called while the pump runs, on the render thread.
struct PhraseEvent {
    int ch;
    int mode;
};
volatile long g_phraseEnded = 0;
volatile long g_phraseEvents = 0;
void __cdecl onPhraseEvent(PhraseEvent* e) {
    g_phraseEvents++;
    if (e != nullptr && e->mode == -1) g_phraseEnded = 1;
}

}  // namespace

bool Core::Impl::boot(std::string* error) {
    int r;
    if (chip == Chip::Ma7) {
        // cfg: +4 rate, +8 back-end (0: offline), +12 user (spec 1.7)
        std::memset(cfg, 0, sizeof cfg);
        cfg[1] = kSampleRate;
        if ((r = emuInit(0, cfg, 0, 0, 0, 0)) != 0) {
            if (error) *error = "Mapi_EmuInitialize failed with " + std::to_string(r) + " (is SMAFMMS7EMU.dll beside the DLLs? It must not be)";
            return false;
        }
        if ((r = mapiInit()) != 0) {
            if (error) *error = "Mapi_Initialize failed with " + std::to_string(r);
            emuTerm();
            return false;
        }
    } else {
        // (rate, USER, back-end 0: offline, driven by MaSound_Generate) (spec 1.6)
        if ((r = emuInit(kSampleRate, options.user, 0)) != 0) {
            if (error) *error = "MaSound_EmuInitialize failed with " + std::to_string(r);
            return false;
        }
    }
    std::memset(storage, 0, sizeof storage);
    if ((r = init(0, storage, 0)) != 0) {
        if (error) *error = "MaSound_Initialize failed with " + std::to_string(r);
        if (chip == Chip::Ma7) mapiTerm();
        emuTerm();
        return false;
    }
    devctl(0x0d, 0, 0, 0);  // initialise the hardware
    devctl(5, 2, 0, 0);     // the lamp follows the sequence
    devctl(6, 0, 0, 0);
    devctl(8, 2, 0, 0);     // the motor follows the sequence
    devctl(9, 0, 0, 0);
    booted = true;
    dirty = false;
    return true;
}

void Core::Impl::closeSequence() {
    if (phrase) {
        phStop(0);
        phRemove(0);
        phrase = false;
        loaded = false;
        started = false;
        return;
    }
    if (live) {
        stopFn(3, fid, 0);
        closeFn(3, fid, 0);
        unloadFn(3, fid, 0);
        del(3);
        live = false;
        func = 1;
        fid = 1;
        return;
    }
    if (!loaded) return;
    if (chip == Chip::Ma7 && midi) {
        melStop(mel);
        melClose(mel);
        melUnload(mel);
        mel = 0;
    } else {
        stopFn(func, fid, 0);
        closeFn(func, fid, 0);
        unloadFn(func, fid, 0);
        del(func);
    }
    loaded = false;
    midi = false;
    started = false;
    func = 1;
    fid = 1;
}

void Core::Impl::terminate() {
    if (!booted) return;
    closeSequence();
    if (phraseReady && phTerm != nullptr) phTerm();
    phraseReady = false;
    term();
    if (chip == Chip::Ma7) mapiTerm();
    emuTerm();
    booted = false;
}

Core::Core() : impl_(new Impl) {
    impl_->bufL.assign(65536, 0);
    impl_->bufR.assign(65536, 0);
    impl_->bufs[0] = impl_->bufL.data();
    impl_->bufs[1] = impl_->bufR.data();
}

Core::~Core() {
    // The DLLs stay loaded until the process ends: freeing them was never measured without EmuTerminate first, and
    // the host process is short-lived anyway.
    if (impl_->open) impl_->terminate();
    impl_->releaseFiles();
    delete impl_;
}

bool Core::isOpen() const { return impl_->open; }
Chip Core::chip() const { return impl_->chip; }
const std::vector<DllInfo>& Core::dlls() const { return impl_->dlls; }
unsigned Core::pumpRva() const { return impl_->pumpRva; }
unsigned Core::swallowedEvents() { return (unsigned)g_swallowed; }
bool Core::loaded() const { return impl_->loaded; }
bool Core::liveActive() const { return impl_->live; }

namespace {

// Opens a file so that nobody can write, delete or rename it while the handle is held, and reads all of it through
// that handle. The handle goes into *held.
bool readHeld(const std::wstring& path, std::vector<HANDLE>* held, std::vector<std::uint8_t>* out, std::string* error) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        *error = "it cannot be opened (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    held->push_back(h);
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size) || size.QuadPart <= 0 || size.QuadPart > 64ll * 1024 * 1024) {
        *error = "its size is not that of an engine";
        return false;
    }
    out->resize((std::size_t)size.QuadPart);
    std::size_t at = 0;
    while (at < out->size()) {
        DWORD got = 0;
        const DWORD want = (DWORD)std::min<std::size_t>(out->size() - at, 1u << 20);
        if (!ReadFile(h, out->data() + at, want, &got, nullptr) || got == 0) {
            *error = "it cannot be read (error " + std::to_string(GetLastError()) + ")";
            return false;
        }
        at += got;
    }
    return true;
}

}  // namespace

namespace {

// The names of the DLLs a PE file imports (its import directory), lower-case; empty when it has none or cannot be read.
std::vector<std::string> importedDlls(const std::vector<std::uint8_t>& b) {
    std::vector<std::string> out;
    auto u16 = [&](std::size_t at) -> std::uint32_t { return at + 2 <= b.size() ? (std::uint32_t)(b[at] | b[at + 1] << 8) : 0; };
    auto u32 = [&](std::size_t at) -> std::uint32_t {
        return at + 4 <= b.size() ? (std::uint32_t)b[at] | (std::uint32_t)b[at + 1] << 8 | (std::uint32_t)b[at + 2] << 16 | (std::uint32_t)b[at + 3] << 24 : 0;
    };
    if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z') return out;
    const std::size_t pe = u32(0x3C);
    if (pe + 0x18 + 0x60 + 16 > b.size() || u32(pe) != 0x4550) return out;
    const std::size_t sections = u16(pe + 6), optSize = u16(pe + 0x14);
    const std::size_t opt = pe + 0x18;
    if (u16(opt) != 0x10B) return out;  // PE32 only: the engines are 32-bit
    const std::uint32_t importRva = u32(opt + 0x68);
    auto offsetOf = [&](std::uint32_t rva, std::size_t* at) {
        const std::size_t table = opt + optSize;
        for (std::size_t i = 0; i < sections && i < 96; i++) {
            const std::size_t s = table + 40 * i;
            const std::uint32_t va = u32(s + 12), vsize = u32(s + 8), raw = u32(s + 20), rawSize = u32(s + 16);
            const std::uint32_t span = vsize > rawSize ? vsize : rawSize;
            if (rva >= va && rva - va < span && rva - va < rawSize) {
                const std::uint64_t off = (std::uint64_t)raw + (rva - va);
                if (off >= b.size()) return false;
                *at = (std::size_t)off;
                return true;
            }
        }
        return false;
    };
    std::size_t desc = 0;
    if (importRva == 0 || !offsetOf(importRva, &desc)) return out;
    for (int i = 0; i < 256 && desc + 20 <= b.size(); i++, desc += 20) {
        const std::uint32_t nameRva = u32(desc + 12);
        if (nameRva == 0) break;
        std::size_t at = 0;
        if (!offsetOf(nameRva, &at)) continue;
        std::string name;
        while (at < b.size() && b[at] != 0 && name.size() < 128) name += (char)(b[at] >= 'A' && b[at] <= 'Z' ? b[at] - 'A' + 'a' : b[at]), at++;
        if (!name.empty() && std::find(out.begin(), out.end(), name) == out.end()) out.push_back(name);
    }
    return out;
}

// The file a handle or a path stands for: volume and file index.
bool fileIdentity(HANDLE h, BY_HANDLE_FILE_INFORMATION* id) { return GetFileInformationByHandle(h, id) != FALSE; }
bool fileIdentity(const std::wstring& path, BY_HANDLE_FILE_INFORMATION* id) {
    HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const bool ok = GetFileInformationByHandle(h, id) != FALSE;
    CloseHandle(h);
    return ok;
}
bool sameFile(const BY_HANDLE_FILE_INFORMATION& a, const BY_HANDLE_FILE_INFORMATION& b) {
    return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh && a.nFileIndexLow == b.nFileIndexLow;
}

std::wstring lowerLong(const std::wstring& path) {
    wchar_t buf[4096];
    const DWORD n = GetLongPathNameW(path.c_str(), buf, 4096);
    std::wstring s = n > 0 && n < 4096 ? std::wstring(buf, n) : path;
    for (wchar_t& c : s) c = (wchar_t)towlower(c);
    while (s.size() > 3 && (s.back() == L'\\' || s.back() == L'/')) s.pop_back();
    return s;
}

// The first part of the path that is a junction or a symbolic link, empty when there is none. (Cloud placeholders,
// which are reparse points too, are not links and pass.)
std::string linkInPath(const std::string& folder) {
    std::string at;
    std::size_t i = 0;
    while (i <= folder.size()) {
        std::size_t next = folder.find_first_of("\\/", i);
        if (next == std::string::npos) next = folder.size();
        at = folder.substr(0, next);
        if (next > 2 && !(at.size() == 2 && at[1] == ':')) {
            WIN32_FIND_DATAW fd;
            HANDLE h = FindFirstFileW(platform::toWidePath(at).c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE) {
                FindClose(h);
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
                    (fd.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT || fd.dwReserved0 == IO_REPARSE_TAG_SYMLINK))
                    return at;
            }
        }
        i = next + 1;
    }
    return std::string();
}

}  // namespace

bool Core::open(Chip chip, const std::string& folderIn, const OpenOptions& options, std::string* error) {
    Impl& m = *impl_;
    if (m.open) {
        if (error) *error = "an engine is already open in this process";
        return false;
    }
    m.chip = chip;
    m.options = options;
    m.folder = platform::absolutePath(folderIn);
    const char* hwName = chip == Chip::Ma7 ? "M7_EmuHw.dll" : "M5_EmuHw.dll";
    const char* smwName = chip == Chip::Ma7 ? "M7_EmuSmw7.dll" : "M5_EmuSmw5.dll";
    const std::vector<ManifestEntry>& manifest = options.manifest != nullptr ? *options.manifest : builtinManifest();

    // No junction or symbolic link on the way to the folder: one could be pointed elsewhere between the hash and the load,
    // where no held file stands in the way (review 6).
    {
        const std::string link = linkInPath(m.folder);
        if (!link.empty()) {
            if (error)
                *error = "The engine folder " + m.folder + " is reached through a link (" + link +
                         "), which could be pointed elsewhere while the engine loads, so it is not used. Settings, Engines can set up a folder of its own.";
            return false;
        }
    }
    // The folder holds the two engine files and no other DLL: the vendor DLLs load the DLLs they import from their
    // own folder before Windows' (LOAD_WITH_ALTERED_SEARCH_PATH), and those would not be checked (review 5).
    {
        std::string others;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(platform::toWidePath(platform::join(m.folder, "*.dll")).c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                const std::string name = platform::narrow(fd.cFileName);
                if (lstrcmpiA(name.c_str(), hwName) != 0 && lstrcmpiA(name.c_str(), smwName) != 0) others += (others.empty() ? "" : ", ") + name;
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        if (!others.empty()) {
            if (error)
                *error = "The engine folder " + m.folder + " holds other DLL files besides " + hwName + " and " + smwName + " (" + others +
                         "). The engine could load them in place of Windows' own, so Edifon uses only a folder that holds just its two files. "
                         "Settings, Engines can set up such a folder.";
            return false;
        }
    }
    m.dlls.clear();
    m.releaseFiles();
    std::vector<std::string> imports;  // of both vendor DLLs, from the bytes hashed
    for (const char* name : {hwName, smwName}) {
        const std::string path = platform::join(m.folder, name);
        std::vector<std::uint8_t> bytes;
        std::string readError;
        if (!readHeld(platform::toWidePath(path), &m.dllFiles, &bytes, &readError)) {
            if (error) *error = std::string(name) + " could not be read in " + m.folder + ": " + readError;
            return false;
        }
        for (const std::string& d : importedDlls(bytes))
            if (std::find(imports.begin(), imports.end(), d) == imports.end()) imports.push_back(d);
        DllInfo info;
        info.file = name;
        info.sha256 = sha256Hex(bytes.data(), bytes.size());
        info.version = fileVersion(platform::toWidePath(path));
        for (const ManifestEntry& e : manifest)
            if (e.engine == chipName(chip) && lstrcmpiA(e.file.c_str(), name) == 0 && e.sha256 == info.sha256) info.inManifest = true;
        m.dlls.push_back(info);
        bool accepted = false;
        for (const std::string& h : options.acceptedHashes) accepted = accepted || h == info.sha256;
        if (!info.inManifest && accepted) {
            // the user's consent covers this hash, which was taken through the handle the file is loaded by; a build
            // known to give a different sound on every run is never played
            const setup::KnownBuild* known = setup::lookup(setup::knownBuilds(), name, info.sha256);
            if (known != nullptr && known->quality == setup::Quality::Unsteady) {
                if (error)
                    *error = std::string(name) + " in " + m.folder + " is a build that gives a different sound on every run (version " +
                             (info.version.empty() ? "unknown" : info.version) + "), so it is not used. Settings, Engines can set up another.";
                return false;
            }
        }
        if (!info.inManifest && !accepted && !options.acceptUnknown) {
            if (error)
                *error = std::string(name) + " in " + m.folder + " is a build of the " + (chip == Chip::Ma7 ? "MA-7" : "MA-5") +
                         " engine that Edifon does not know (version " + (info.version.empty() ? "unknown" : info.version) + ", SHA-256 " +
                         info.sha256 + "), so it is not used. Settings, Engines can set up the engines Edifon knows.";
            return false;
        }
    }

    // Every DLL the vendor DLLs import, loaded first from the Windows system folder: resolving their imports by name
    // then finds these, and a file put into the engine folder meanwhile is never taken (review 6).
    for (const std::string& d : imports) {
        if (lstrcmpiA(d.c_str(), hwName) == 0 || lstrcmpiA(d.c_str(), smwName) == 0) continue;
        if (GetModuleHandleW(platform::widen(d).c_str()) != nullptr) continue;
        if (loadSystemDll(platform::widen(d).c_str()) == nullptr) {
            if (error) *error = std::string(smwName) + " needs " + d + ", which is not in the Windows system folder, so the engine is not used.";
            return false;
        }
    }
    const std::wstring wfolder = platform::toWidePath(m.folder);
    if (chip == Chip::Ma7) {
        // M7_EmuHw.dll finds itself by its bare name, so its folder must be on the search path (spec 1.7)
        SetCurrentDirectoryW(platform::widen(m.folder).c_str());
    }
    const std::wstring smwPath = platform::toWidePath(platform::join(m.folder, smwName));
    m.smw = LoadLibraryExW(smwPath.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (m.smw == nullptr) {
        if (error) *error = std::string(smwName) + " did not load (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    if (!m.resolve(error)) return false;
    if (chip == Chip::Ma5) {
        // the chip DLL by its full path, not by the search order (spec 1.6, point 5)
        std::string ansi;
        if (!ansiPath(platform::widen(platform::join(m.folder, hwName)), &ansi)) {
            if (error) *error = "the engine folder's path cannot be written in this system's code page: " + m.folder;
            return false;
        }
        m.setEmuPath(ansi.c_str());
    }
    m.pumpRva = findPump((const unsigned char*)m.smw, chip);
    if (m.pumpRva == 0) {
        if (error) *error = std::string("the sequencer pump was not found in ") + smwName;
        return false;
    }
    m.pump = (PumpFn)((unsigned char*)m.smw + m.pumpRva);
    void* original = patchImport(m.smw, "KERNEL32.dll", "SetEvent", (void*)guardedSetEvent);
    if (original == nullptr) {
        if (error) *error = std::string(smwName) + " does not import SetEvent, so its worker thread cannot be held";
        return false;
    }
    if (original != (void*)guardedSetEvent) g_realSetEvent = (BOOL(WINAPI*)(HANDLE))original;
    if (!m.boot(error)) return false;
    // What came from the engine folder: only the two files hashed, and they are the very files held (review 6).
    {
        BY_HANDLE_FILE_INFORMATION held[2];
        const bool haveHeld = m.dllFiles.size() == 2 && fileIdentity(m.dllFiles[0], &held[0]) && fileIdentity(m.dllFiles[1], &held[1]);
        const std::wstring folderKey = lowerLong(platform::toWidePath(m.folder));
        int engineModules = 0;
        std::string stranger;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
        if (snap != INVALID_HANDLE_VALUE) {
            MODULEENTRY32W me;
            me.dwSize = sizeof me;
            for (BOOL more = Module32FirstW(snap, &me); more; more = Module32NextW(snap, &me)) {
                const std::wstring path = me.szExePath;
                BY_HANDLE_FILE_INFORMATION id;
                const bool known = haveHeld && fileIdentity(path, &id) && (sameFile(id, held[0]) || sameFile(id, held[1]));
                if (known) {
                    engineModules++;
                    continue;
                }
                std::wstring dir = lowerLong(path);
                const std::size_t slash = dir.find_last_of(L"\\/");
                dir = slash == std::wstring::npos ? std::wstring() : dir.substr(0, slash);
                if (dir == folderKey || (dir.size() > folderKey.size() && dir.compare(0, folderKey.size() + 1, folderKey + L"\\") == 0))
                    stranger = platform::narrow(path);
            }
            CloseHandle(snap);
        }
        if (!stranger.empty() || (snap != INVALID_HANDLE_VALUE && engineModules < 2)) {
            m.terminate();
            if (error)
                *error = !stranger.empty() ? "The engine loaded " + stranger + ", which is not one of its two files, so it is not used."
                                           : std::string("The engine's DLLs that were loaded are not the files that were checked, so the engine is not used.");
            return false;
        }
    }
    m.open = true;
    return true;
}

bool Core::reinit(std::string* error) {
    Impl& m = *impl_;
    if (!m.open) {
        if (error) *error = "no engine is open";
        return false;
    }
    m.terminate();
    if (!m.boot(error)) {
        m.open = false;
        return false;
    }
    return true;
}

LoadResult Core::load(core::ByteSpan input) {
    Impl& m = *impl_;
    LoadResult res;
    res.kind = detectFileKind(input);
    if (!m.open) {
        res.code = kNotOpen;
        res.message = "the engine is not running";
        return res;
    }
    if (m.dirty || m.loaded || m.live) {
        std::string error;
        if (!reinit(&error)) {
            res.code = kNotOpen;
            res.message = "the engine could not be initialised again: " + error;
            return res;
        }
    }
    m.dirty = true;
    m.pendingPosition = 0;
    m.passes = 1;
    m.started = false;

    if (res.kind == FileKind::Phrase) {
        // a SMAF Phrase goes through the phrase interface, not MaSound_Create: converter 2 is refused (spec 13)
        if (m.chip != Chip::Ma5 || m.phInit == nullptr || m.phSetData == nullptr || m.phPlay == nullptr || m.phStop == nullptr ||
            m.phRemove == nullptr || m.phStatus == nullptr) {
            res.code = kNotAvailable;
            res.message = m.chip == Chip::Ma7 ? "the MA-7 engine's phrase interface is not driven yet" : "this engine build has no phrase interface";
            return res;
        }
        if (m.phChecker != nullptr) {
            const long c = (long)m.phChecker(input.data, (unsigned long)input.size, nullptr);
            if (c < 0) {
                res.stage = 1;
                res.code = (int)c;
                res.message = "the phrase was refused by its checker";
                return res;
            }
        }
        int r = 0;
        if (!m.phraseReady) {
            if ((r = m.phInit()) != 0) {
                res.stage = 2;
                res.code = r < 0 ? r : -1;
                res.message = "Phrase_Initialize failed";
                return res;
            }
            m.phraseReady = true;
            if (m.phSetEv != nullptr) m.phSetEv(&onPhraseEvent);
        }
        m.data.assign(input.data, input.data + input.size);  // the DLL reads it while it plays
        if ((r = m.phSetData(0, m.data.data(), (unsigned long)m.data.size(), 1)) != 0) {
            res.stage = 3;
            res.code = r < 0 ? r : -1;
            res.message = "the phrase was refused at SetData";
            return res;
        }
        if (m.phSetVolume != nullptr) m.phSetVolume(0, 127);
        if (m.phSetPanpot != nullptr) m.phSetPanpot(0, 64);
        m.phrase = true;
        m.loaded = true;
        res.ok = true;
        res.lengthMs = m.phLength != nullptr ? (int)(long)m.phLength(0) : 0;
        return res;
    }

    if (res.kind == FileKind::Midi) {
        std::size_t off = 0, len = 0;
        if (!midiSpan(input, &off, &len)) {
            res.stage = 2;
            res.code = -24;  // MASMW_ERROR_UNSUPPORTED, as the reference renderer reports it
            res.message = "a RIFF file without a MIDI data chunk";
            return res;
        }
        m.data.assign(input.data + off, input.data + off + len);
        if (m.chip == Chip::Ma5 && mipMutesAllChannels(core::ByteSpan(m.data.data(), m.data.size()))) {
            res.stage = 2;
            res.code = -3;  // MASMW_ERROR_RESOURCE_OVER, as the reference renderer reports it
            res.message = "every channel of this SP-MIDI file needs more than 16 voices; the MA-5 would play it in silence";
            return res;
        }
        int r;
        if (m.chip == Chip::Ma7) {
            r = m.melLoad(m.data.data(), (unsigned)m.data.size(), 4, 0);
            if (r <= 0) {
                res.stage = 2;
                res.code = r < 0 ? r : -1;
                res.message = "the MA-7 refused the MIDI file";
                return res;
            }
            m.mel = r;
            m.loaded = m.midi = true;
            std::memset(m.melArg, 0, sizeof m.melArg);
            m.melOpenArgInit(m.melArg);
            r = m.melOpen(m.mel, m.melArg);
            if (r < 0) {
                m.closeSequence();
                res.stage = 3;
                res.code = r;
                res.message = "the MA-7 could not open the MIDI file";
                return res;
            }
            res.ok = true;
            res.lengthMs = m.melCtl(kMelLength, 0);
            return res;
        }
        m.func = 5;
        r = m.create(5);
        if (r != 5) {
            res.stage = 1;
            res.code = r < 0 ? r : -1;
            res.message = "the MA-5 has no MIDI converter";
            m.func = 1;
            return res;
        }
    } else {
        m.data.assign(input.data, input.data + input.size);
        m.func = 1;
        const int r = m.create(1);
        if (r != 1) {
            res.stage = 1;
            res.code = r < 0 ? r : -1;
            res.message = "the SMAF converter could not be created";
            return res;
        }
    }
    int r = m.loadFn(m.func, m.data.data(), (unsigned)m.data.size(), 1, nullptr, nullptr);
    if (r < 1) {
        m.del(m.func);
        res.stage = 2;
        res.code = r < 0 ? r : -1;
        res.message = "the file was refused at load";
        m.func = 1;
        return res;
    }
    m.fid = r;
    m.loaded = true;
    m.midi = res.kind == FileKind::Midi;
    if ((r = m.openFn(m.func, m.fid, 0, 0)) != 0) {
        m.closeSequence();
        res.stage = 3;
        res.code = r < 0 ? r : -1;
        res.message = "the file was refused at open";
        return res;
    }
    if ((r = m.standby(m.func, m.fid, 0)) != 0) {
        m.closeSequence();
        res.stage = 4;
        res.code = r < 0 ? r : -1;
        res.message = "the file was refused at standby";
        return res;
    }
    m.ctlValue(0, 127);
    m.ctlValue(2, 0);
    m.ctlValue(1, 100);
    res.ok = true;
    res.lengthMs = m.ctl(5, nullptr);
    return res;
}

void Core::unload() {
    Impl& m = *impl_;
    if (m.open) m.closeSequence();
}

int Core::start(int passes, int positionMs) {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (!m.loaded) return kNothingLoaded;
    // MaSound_Start takes 0 (endless) to 255 passes (measured: 256 is refused with -2)
    if (passes < 0 || passes > 255 || positionMs < -1) return kBadArgument;
    if (positionMs < 0) positionMs = m.pendingPosition;
    m.passes = passes;
    int r;
    if (m.phrase) {
        // a start while playing restarts: stop first (the sequencer refuses Play while it plays)
        const int state = (int)m.phStatus(0) & 0x0F;
        if (state == 3 || state == 4 || state == 5) m.phStop(0);
        if (m.phSeek != nullptr) m.phSeek(0, (long)positionMs);
        else if (positionMs > 0) return kNotAvailable;
        r = m.phPlay(0, passes);
        m.started = r == 0;
        m.pendingPosition = 0;
        return r;
    }
    if (m.chip == Chip::Ma7 && m.midi) {
        if (positionMs != 0) return kNotAvailable;  // Mapi_Melody_Seek's arguments are not established
        r = m.melCtl(kMelRepeat, passes != 0 ? passes : 1);
        if (r == 0) r = m.melStandby(m.mel, 0, 0);
        if (r == 0) r = m.melStart(m.mel);
        m.started = r == 0;
        return r;
    }
    // Seek and Start are refused while the sequence plays (spec 5.5): a start then is a restart
    if (m.started && m.ctl(6, nullptr) == 4) m.stopFn(m.func, m.fid, 0);
    if (m.chip == Chip::Ma7) m.ctlValue(0x1b, passes);  // the MA-7 reads the pass count here (spec 5.6)
    r = m.seekFn(m.func, m.fid, positionMs, 0, 0);
    if (r == 0) r = m.startFn(m.func, m.fid, passes, 0);
    m.started = r == 0;
    m.pendingPosition = 0;
    return r;
}

int Core::stop() {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (!m.loaded) return kNothingLoaded;
    m.started = false;
    if (m.phrase) return m.phStop(0);
    if (m.chip == Chip::Ma7 && m.midi) return m.melStop(m.mel);
    return m.stopFn(m.func, m.fid, 0);
}

int Core::seek(int positionMs) {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (!m.loaded) return kNothingLoaded;
    if (positionMs < 0) return kBadArgument;
    if (m.chip == Chip::Ma7 && m.midi) return kNotAvailable;
    if (m.phrase) {
        if (m.phSeek == nullptr) return kNotAvailable;
        if (m.started) {
            m.phStop(0);
            return start(m.passes, positionMs);
        }
        m.pendingPosition = positionMs;
        return 0;
    }
    // Seek works only in the ready state; while playing it is Stop, Seek, Start (spec 5.5)
    const int state = m.ctl(6, nullptr);
    if (state == 4) {
        m.stopFn(m.func, m.fid, 0);
        return start(m.passes, positionMs);
    }
    m.pendingPosition = positionMs;
    return 0;
}

int Core::setVolume(int volume) {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (!m.loaded && !m.live) return kNothingLoaded;
    if (volume < 0 || volume > 127) return kBadArgument;
    if (m.phrase) return m.phSetVolume != nullptr ? m.phSetVolume(0, volume), 0 : kNotAvailable;
    if (m.chip == Chip::Ma7 && m.midi) return m.melCtl(kMelVolume, volume);
    return m.ctlValue(0, volume);
}

int Core::setTempo(int percent) {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (!m.loaded) return kNothingLoaded;
    if (m.phrase) return kNotAvailable;  // the phrase interface has no speed control
    // MaSound_Control 1 takes 70..130 % (spec 3.2); nothing else is passed to the DLL
    if (percent < 70) percent = 70;
    if (percent > 130) percent = 130;
    if (m.chip == Chip::Ma7 && m.midi) return m.melCtl(kMelTempo, percent);
    return m.ctlValue(1, percent);
}

int Core::setKey(int semitones) {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (!m.loaded) return kNothingLoaded;
    if (m.phrase) return kNotAvailable;  // nor a key shift
    // MaSound_Control 2 takes -12..12 semitones (spec 3.2)
    if (semitones < -12) semitones = -12;
    if (semitones > 12) semitones = 12;
    if (m.chip == Chip::Ma7 && m.midi) return m.melCtl(kMelKey, semitones);
    return m.ctlValue(2, semitones);
}

int Core::getLengthMs() {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (!m.loaded) return kNothingLoaded;
    if (m.chip == Chip::Ma7 && m.midi) return m.melCtl(kMelLength, 0);
    if (m.phrase) return m.phLength != nullptr ? (int)(long)m.phLength(0) : kNotAvailable;
    return m.ctl(5, nullptr);
}

int Core::startLive() {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (m.chip != Chip::Ma5) return kNotAvailable;  // spec 4.6: the MA-7 path is not verified
    if (m.live) return 0;
    if (m.loaded) return kWrongState;  // a file sequence and a realtime one cannot be open together (spec 4.4)
    if (m.dirty) {
        std::string error;
        if (!reinit(&error)) return kNotOpen;
    }
    m.dirty = true;
    int r = m.create(3);
    if (r != 3) return r < 0 ? r : -1;
    r = m.loadFn(3, nullptr, 0, 0, nullptr, nullptr);
    if (r < 1) {
        m.del(3);
        return r < 0 ? r : -1;
    }
    m.func = 3;
    m.fid = r;
    m.live = true;
    if ((r = m.openFn(3, m.fid, 0, 0)) != 0 || (r = m.standby(3, m.fid, 0)) != 0) {
        m.closeSequence();
        return r < 0 ? r : -1;
    }
    m.ctlValue(0, 127);
    r = m.startFn(3, m.fid, 0, 0);
    if (r != 0) m.closeSequence();
    return r;
}

int Core::midiMessage(const std::uint8_t* bytes, std::size_t size) {
    Impl& m = *impl_;
    if (!m.open) return kNotOpen;
    if (!m.live) return m.chip == Chip::Ma7 ? kNotAvailable : kWrongState;
    if (bytes == nullptr || size == 0 || size > 65536) return kBadArgument;
    if (size <= 3) {
        // short messages are packed little-endian into a dword (spec 4.1)
        std::uint32_t packed = 0;
        for (std::size_t i = 0; i < size; i++) packed |= (std::uint32_t)bytes[i] << (8 * i);
        return m.control(3, m.fid, 7, &packed, 0);
    }
    struct {
        const std::uint8_t* msg;
        unsigned long size;
    } message = {bytes, (unsigned long)size};
    return m.control(3, m.fid, 8, &message, 0);
}

void Core::render(std::int16_t* out, BlockStatus* status) {
    Impl& m = *impl_;
    BlockStatus st;
    if (!m.open) {
        std::memset(out, 0, kBlockFrames * 4);
        if (status) *status = st;
        return;
    }
    g_generateThread = GetCurrentThreadId();
    if (m.chip == Chip::Ma7) m.generate(m.bufs, kBlockFrames);
    else m.generate(m.bufL.data(), m.bufR.data(), kBlockFrames);
    g_generateThread = 0;
    m.pump();
    int peakL = 0, peakR = 0;
    unsigned rails = 0;
    for (unsigned k = 0; k < kBlockFrames; k++) {
        int l, r;
        if (m.chip == Chip::Ma7) {
            l = m.bufL[k];
            r = m.bufR[k];
            l = l > 32767 ? 32767 : (l < -32768 ? -32768 : l);
            r = r > 32767 ? 32767 : (r < -32768 ? -32768 : r);
        } else {
            l = ((const std::int16_t*)m.bufL.data())[k];
            r = ((const std::int16_t*)m.bufR.data())[k];
        }
        out[2 * k] = (std::int16_t)l;
        out[2 * k + 1] = (std::int16_t)r;
        const int al = l < 0 ? -l : l, ar = r < 0 ? -r : r;
        if (al > peakL) peakL = al;
        if (ar > peakR) peakR = ar;
        rails += (al >= 32766) + (ar >= 32766);
    }
    st.peakLeft = (std::int16_t)(peakL > 32767 ? 32767 : peakL);
    st.peakRight = (std::int16_t)(peakR > 32767 ? 32767 : peakR);
    st.railSamples = (std::uint16_t)rails;
    const int info = m.getInfo(4);
    st.lamp = (info & 1) != 0;
    st.motor = (info & 2) != 0;
    if (m.loaded || m.live) {
        if (m.phrase) {
            // 1 no data, 2 ready, 3 playing, 4 ending, 5 paused (+0x10 linked); the end event says so too
            const int s = m.phStatus != nullptr ? (int)m.phStatus(0) & 0x0F : 0;
            st.playing = s == 3 || s == 4;  // the status alone: an end event of a stop may come after a restart
            st.positionMs = m.phPosition != nullptr ? (int)(long)m.phPosition(0) : 0;
            if (st.positionMs < 0) st.positionMs = 0;  // -1 once it has ended (measured)
        } else if (m.chip == Chip::Ma7 && m.midi) {
            st.playing = m.melCtl(kMelState, 0) == 4;
            st.positionMs = m.melCtl(kMelPosition, 0);
        } else {
            st.playing = m.ctl(6, nullptr) == 4;
            st.positionMs = m.ctl(4, nullptr);
        }
    }
    if (status) *status = st;
}

}  // namespace edifon::engine
