#include "engine/setup.h"

#include <set>

#include "engine/consent.h"

#include <windows.h>

#include <shlobj.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/bytes.h"
#include "engine/sha256.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/win32_util.h"

namespace edifon::engine::setup {

namespace {

// An engine DLL is one to ten megabytes; a file far larger is not one and is not read.
const std::size_t kMaxEngineFile = 32u * 1024u * 1024u;

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

bool sameName(const std::string& a, const std::string& b) { return lower(a) == lower(b); }

std::string environment(const wchar_t* name) {
    wchar_t buf[2048];
    const DWORD n = GetEnvironmentVariableW(name, buf, 2048);
    if (n == 0 || n >= 2048) return std::string();
    return platform::narrow(std::wstring(buf, n));
}

// --- what the engine host calls in each file (docs/spec/engine-dll-api.md 1.3 to 1.5) ---------------------------

const char* const kChip5Exports[] = {"Hw_Initialize", "Hw_Generate", nullptr};
const char* const kMiddleware5Exports[] = {"MaSound_EmuInitialize", "MaSound_Generate", "MaSound_SetEmuPath", "MaSound_Create", nullptr};
const char* const kChip7Exports[] = {"Hw_Initialize", "Hw_Generate", nullptr};
const char* const kMiddleware7Exports[] = {"Mapi_EmuInitialize", "Mapi_EmuGenerate", "MaSound_Create", nullptr};

const char* const* requiredExports(const std::string& file) {
    const std::string f = lower(file);
    if (f == "m5_emuhw.dll") return kChip5Exports;
    if (f == "m5_emusmw5.dll") return kMiddleware5Exports;
    if (f == "m7_emuhw.dll") return kChip7Exports;
    if (f == "m7_emusmw7.dll") return kMiddleware7Exports;
    return nullptr;
}

// The exported names of a 32-bit PE image held in memory. Every read is bounded; a damaged or hostile file gives
// an empty or partial list, never a crash.
std::vector<std::string> exportNames(core::ByteSpan bytes) {
    std::vector<std::string> names;
    core::ByteReader r(bytes);
    if (bytes.size < 0x40 || r.u16le() != 0x5A4D) return names;  // "MZ"
    r.seek(0x3C);
    const std::uint32_t pe = r.u32le();
    r.seek(pe);
    if (r.failed() || r.u32le() != 0x00004550) return names;      // "PE\0\0"
    r.skip(2);                                                     // machine
    const std::uint16_t sections = r.u16le();
    r.skip(12);
    const std::uint16_t optionalSize = r.u16le();
    r.skip(2);
    const std::size_t optional = r.position();
    if (r.u16le() != 0x10B || optionalSize < 104) return names;   // PE32 with an export directory entry
    r.seek(optional + 96);
    const std::uint32_t exportRva = r.u32le();
    const std::uint32_t exportSize = r.u32le();
    if (r.failed() || exportRva == 0 || exportSize == 0) return names;
    struct Section { std::uint32_t va, size, raw, rawSize; };
    std::vector<Section> table;
    r.seek(optional + optionalSize);
    for (int i = 0; i < sections && i < 96 && !r.failed(); i++) {
        r.skip(8);
        Section s;
        s.size = r.u32le();
        s.va = r.u32le();
        s.rawSize = r.u32le();
        s.raw = r.u32le();
        r.skip(16);
        table.push_back(s);
    }
    auto offsetOf = [&](std::uint32_t rva, std::size_t* out) {
        for (const Section& s : table) {
            const std::uint32_t span = std::max(s.size, s.rawSize);
            if (rva >= s.va && rva - s.va < span && rva - s.va < s.rawSize) {
                // in 64 bits: a raw offset near 4 GB must not wrap to a small number in a 32-bit size_t
                const std::uint64_t at = (std::uint64_t)s.raw + (std::uint64_t)(rva - s.va);
                if (at >= (std::uint64_t)bytes.size) return false;
                *out = (std::size_t)at;
                return true;
            }
        }
        return false;
    };
    std::size_t dir = 0;
    if (!offsetOf(exportRva, &dir)) return names;
    r.seek(dir + 24);
    const std::uint32_t count = r.u32le();
    r.skip(4);
    const std::uint32_t namesRva = r.u32le();
    std::size_t list = 0;
    if (r.failed() || count > 20000 || !offsetOf(namesRva, &list)) return names;
    for (std::uint32_t i = 0; i < count; i++) {
        r.seek(list + 4 * (std::size_t)i);
        const std::uint32_t nameRva = r.u32le();
        std::size_t at = 0;
        if (r.failed() || !offsetOf(nameRva, &at)) break;
        std::string name;
        while (at < bytes.size && bytes.data[at] != 0 && name.size() < 256) name += (char)bytes.data[at++];
        names.push_back(name);
    }
    return names;
}

std::string fileVersion(const std::string& path) { return fileVersionOf(platform::toWidePath(path)); }

std::string engineOfFile(const std::string& file) {
    const std::string f = lower(file);
    if (f == "m5_emuhw.dll" || f == "m5_emusmw5.dll") return "ma5";
    if (f == "m7_emuhw.dll" || f == "m7_emusmw7.dll") return "ma7";
    return std::string();
}

bool isChipFile(const std::string& file) {
    const std::string f = lower(file);
    return f == "m5_emuhw.dll" || f == "m7_emuhw.dll";
}

// --- places of Yamaha's tools (read from their installers; docs/dev/engines.md) ----------------------------------

// Windows Installer components of the chip DLL in the MSI packages that carry the engines. Each was read from the
// package's File and Component tables; the middleware lies in the same folder.
struct MsiComponent {
    const char* id;
    const char* product;
};
const MsiComponent kMsiComponents[] = {
    {"{9E0EDAAB-B8E5-4E42-ADA4-3DE52AF0F850}", "YAMAHA ATS-MA5-SMAF"},
    {"{154E3CC8-383F-44F2-A75E-260EA018B2E1}", "YAMAHA ATS-MA3-L"},
    {"{6BCA7168-465B-4787-8CF9-5AC87BA29B70}", "YAMAHA ATS-SMAFPhraseL2"},
    {"{794B224B-26EC-49E9-B70C-A1BD12F2211C}", "YAMAHA ATS-MA5-N"},
    {"{30051930-5AC2-46EC-86CD-77D5818EE7C3}", "YAMAHA ATS-MA5-L"},
    {"{7F59C9D2-3C7F-4E0A-A1C1-A902EB753D06}", "YAMAHA ATS-MA5-S"},
    {"{8085DA07-B49A-44F5-B392-ECF60C018920}", "YAMAHA ATS-MA2-SMAF"},
    {"{2CDC77C7-240A-43A2-B30E-2EE408E28741}", "YAMAHA ATS-MA2-P"},
    {"{18487965-DCF3-4E72-A37F-EA8D7B28695B}", "YAMAHA SMAF Sound Decorator"},
    {"{7EE12B28-2E97-4D43-A231-CF2DBBBCE47E}", "YAMAHA MidRadio Player"},
    {"{C411C962-1FDA-89CE-D271-AE24AF994688}", "Yamaha Wave Sound Decorator"},
    {"{43710830-8B90-4B2D-8169-013D6FD62E87}", "Becky! HV Plug-in"},
};

// InstallShield setups (setup.ini ProductGUID): their uninstall entry holds the install folder.
struct SetupProduct {
    const char* guid;
    const char* product;
};
const SetupProduct kSetupProducts[] = {
    {"{1C72C369-BFA3-475A-985E-2ECEEF442AE8}", "Yamaha MCP-MA7"},
    {"{BF6A2102-1833-43EF-B65F-AA331B44E105}", "Yamaha ATS-MA7-SMAF"},
    {"{C1D3D316-36E5-4451-B2E1-B3B7CB3DF548}", "Yamaha ATS-MA7-MFi"},
    {"{C36B300B-89BC-4A6D-AEDA-C1F8C4F7D706}", "SCAS-MA7-SMAF"},
    {"{3DA024EA-9D2F-419D-99F8-89C4194F3B55}", "YAMAHA HV-Script Decorator (JP)"},
    {"{053BF8C0-06A2-405A-A5AC-370D05AA4552}", "YAMAHA HV-Script Decorator (N)"},
};

std::string regString(HKEY key, const wchar_t* name) {
    wchar_t buf[1024];
    DWORD size = sizeof buf - sizeof(wchar_t), type = 0;
    if (RegQueryValueExW(key, name, nullptr, &type, (BYTE*)buf, &size) != ERROR_SUCCESS) return std::string();
    if (type != REG_SZ && type != REG_EXPAND_SZ) return std::string();
    buf[size / sizeof(wchar_t)] = 0;
    if (type == REG_EXPAND_SZ) {
        wchar_t expanded[1024];
        const DWORD n = ExpandEnvironmentStringsW(buf, expanded, 1024);
        if (n == 0 || n > 1024) return std::string();
        return platform::narrow(std::wstring(expanded));
    }
    return platform::narrow(std::wstring(buf));
}

// A folder as a key: normalised, lower-case, without a trailing separator ("c:\\x\\" and "c:\\x" are one folder).
std::string folderKeyOf(const std::string& path) { return consent::folderKey(path); }

void addPlace(std::vector<Place>* out, PlaceKind kind, const std::string& path, const std::string& product, int depth) {
    // only absolute paths: a relative one (from the registry, an MSI record or the environment) would be read
    // against the current folder
    if (path.empty() || !platform::isAbsolute(path) || !platform::dirExists(path)) return;
    const std::string key = folderKeyOf(path);
    for (const Place& p : *out)
        if (folderKeyOf(p.path) == key) return;
    Place p;
    p.kind = kind;
    p.path = path;
    p.product = product;
    p.depth = depth;
    out->push_back(p);
}

void msiPlaces(std::vector<Place>* out) {
    // msi.dll is loaded only for this: the program does not depend on it
    typedef INT(WINAPI * LocateFn)(LPCWSTR, LPWSTR, DWORD*);
    HMODULE msi = loadSystemDll(L"msi.dll");
    if (msi == nullptr) return;
    LocateFn locate = (LocateFn)(void*)GetProcAddress(msi, "MsiLocateComponentW");
    if (locate != nullptr) {
        for (const MsiComponent& c : kMsiComponents) {
            wchar_t path[MAX_PATH * 2];
            DWORD size = MAX_PATH * 2;
            const INT st = locate(platform::widen(c.id).c_str(), path, &size);
            if (st == 3 /* INSTALLSTATE_LOCAL */) addPlace(out, PlaceKind::InstalledTool, platform::dirName(platform::narrow(path)), c.product, 0);
        }
    }
    FreeLibrary(msi);
}

void uninstallPlaces(std::vector<Place>* out) {
    struct Root {
        HKEY key;
        REGSAM view;
    };
    const Root roots[] = {{HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY}, {HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY}, {HKEY_CURRENT_USER, 0}};
    const wchar_t* base = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
    for (const Root& root : roots) {
        HKEY uninstall = nullptr;
        if (RegOpenKeyExW(root.key, base, 0, KEY_READ | root.view, &uninstall) != ERROR_SUCCESS) continue;
        for (DWORD i = 0; i < 5000; i++) {
            wchar_t name[256];
            DWORD len = 256;
            if (RegEnumKeyExW(uninstall, i, name, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            HKEY entry = nullptr;
            if (RegOpenKeyExW(uninstall, name, 0, KEY_READ | root.view, &entry) != ERROR_SUCCESS) continue;
            const std::string keyName = platform::narrow(name);
            std::string product;
            for (const SetupProduct& p : kSetupProducts)
                if (sameName(keyName, p.guid) || sameName(keyName, std::string("InstallShield_") + p.guid)) product = p.product;
            const std::string publisher = lower(regString(entry, L"Publisher"));
            if (product.empty() && publisher.find("yamaha") != std::string::npos) product = regString(entry, L"DisplayName");
            if (!product.empty()) addPlace(out, PlaceKind::InstalledTool, regString(entry, L"InstallLocation"), product, 3);
            RegCloseKey(entry);
        }
        RegCloseKey(uninstall);
    }
}

std::string shellFolder(int csidl) {
    wchar_t buf[MAX_PATH + 1];
    if (FAILED(SHGetFolderPathW(nullptr, csidl, nullptr, 0, buf))) return std::string();
    return platform::narrow(buf);
}

// --- searching ----------------------------------------------------------------------------------------------------

struct Search {
    const FindOptions& options;
    const std::vector<KnownBuild>& table;
    const std::atomic<bool>* cancel;
    FindProgress* progress;
    platform::Mutex* lock;
    FindResult result;
    std::set<std::string> visited;  // folder keys
    std::vector<std::pair<EngineFile, int>> files;  // and the index of their place

    bool stopped() {
        if (cancel != nullptr && cancel->load()) result.cancelled = true;
        if (result.foldersVisited >= options.maxFolders || result.filesExamined >= options.maxFiles) result.limited = true;
        return result.cancelled || result.limited;
    }

    void report(const std::string& folder) {
        if (progress == nullptr) return;
        if (lock != nullptr) lock->lock();
        progress->foldersVisited = result.foldersVisited;
        progress->filesExamined = result.filesExamined;
        progress->folder = folder;
        if (lock != nullptr) lock->unlock();
    }

    // A folder's entries, at most kMaxEntries of them (a share with millions of files must not fill the memory of a
    // 32-bit process), stopping when the search is cancelled.
    static const std::size_t kMaxEntries = 20000;
    bool listBounded(const std::string& folder, std::vector<platform::DirEntry>* out) {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(platform::toWidePath(platform::join(folder, "*")).c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return false;
        do {
            const std::wstring name = fd.cFileName;
            if (name == L"." || name == L"..") continue;
            if (out->size() >= kMaxEntries) {
                result.limited = true;
                break;
            }
            if ((out->size() & 1023) == 0 && cancel != nullptr && cancel->load()) {
                result.cancelled = true;
                break;
            }
            platform::DirEntry e;
            e.name = platform::narrow(name);
            e.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            e.size = ((std::uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            // a junction or folder link is not followed (it may point above itself)
            if (e.isDir && (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) continue;
            out->push_back(e);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
        return true;
    }

    void walk(const std::string& folder, int depth, int placeIndex) {
        if (stopped()) return;
        const std::string key = folderKeyOf(folder);
        if (!visited.insert(key).second) return;
        result.foldersVisited++;
        report(folder);
        std::vector<platform::DirEntry> entries;
        if (!listBounded(folder, &entries)) return;
        for (const platform::DirEntry& e : entries) {
            if (e.isDir || engineOfFile(e.name).empty() || e.size > kMaxEngineFile) continue;
            if (stopped()) return;
            result.filesExamined++;
            files.push_back(std::make_pair(examine(platform::join(folder, e.name), table), placeIndex));
        }
        if (depth <= 0) return;
        for (const platform::DirEntry& e : entries)
            if (e.isDir) walk(platform::join(folder, e.name), depth - 1, placeIndex);
    }
};

int qualityRank(Quality q) { return (int)q; }

}  // namespace

// --- the table ----------------------------------------------------------------------------------------------------

const char* qualityName(Quality q) {
    switch (q) {
        case Quality::Reference: return "reference";
        case Quality::Close: return "close";
        case Quality::Old: return "old";
        case Quality::Unsteady: return "unsteady";
        default: return "unknown";
    }
}

const std::vector<KnownBuild>& knownBuilds() {
    // docs/spec/engine-dll-api.md 1.1 (hashes, measured on every copy in edifon-ref) and 10 (how each plays)
    static const std::vector<KnownBuild> table = {
        {"ma5", "M5_EmuHw.dll", "1.5.0.0", "7b9b13703a37576dd274af4b8dd62f742f5d14229a41ee4475c6f24d650df62c", Quality::Unsteady},
        {"ma5", "M5_EmuHw.dll", "1.5.1.0", "b0b46d93c93c177f6f67f89d221178c084fcf24bb0b0c8b121e76cb53e4c3ea1", Quality::Unsteady},
        {"ma5", "M5_EmuHw.dll", "1.5.2.0", "52121703cb50c4dfaa41b932d0c4994b7f14a29b3afd1698ecde5c8ecf0224a1", Quality::Unsteady},
        {"ma5", "M5_EmuHw.dll", "1.5.3.0", "c85c3be4b6de3407503d43e06e4ba63dc4b99af484f6c6ca12c793be3e4fb6e0", Quality::Unsteady},
        {"ma5", "M5_EmuHw.dll", "1.5.5.0", "953a01844c11b092e40f453886be857259266e231123eb87a3dfc49267ebff51", Quality::Reference},
        {"ma5", "M5_EmuHw.dll", "1.5.6.0", "665c88dffb84e038298aa159eca36ff5e251a7e408095cc9aabc288a5e0c45ad", Quality::Close},
        {"ma5", "M5_EmuHw.dll", "1.6.0.0", "f2702720d01730b3555d042cd22edd5ff58066b59da8f11241236170f26c4732", Quality::Close},
        {"ma5", "M5_EmuSmw5.dll", "1.4.0.1", "86682453a48726dee58473ba87ea9c557b98cffb0fe85a73fc50732f290c34b0", Quality::Old},
        {"ma5", "M5_EmuSmw5.dll", "2.0.1.0", "0e31ef0103ef6ee387866ee93e0dcbf14bcc5787b940bba8bb2a8968da420e53", Quality::Old},
        {"ma5", "M5_EmuSmw5.dll", "2.0.1.1", "07aae50d7ea6c37c98841071ffe620b4af3dcc03c368b952d5d158dd65eb0346", Quality::Old},
        {"ma5", "M5_EmuSmw5.dll", "2.0.1.4", "76630ad519f0e357c7ce39254feb0e2342bc7995b9f5727220d4e024fbd6d299", Quality::Reference},
        {"ma5", "M5_EmuSmw5.dll", "2.0.1.6", "d6f890ba045351810c032e469b09a4f9d2870494d8acc07da023abf0cec96a3a", Quality::Close},
        {"ma5", "M5_EmuSmw5.dll", "2.1.0.1", "1f63021ee2d559a3864ac48f9c9b5523a892ac9a33645f8be77386cb1e8031f0", Quality::Close},
        {"ma5", "M5_EmuSmw5.dll", "2.2.0.0", "9bd7a8e24f9fb6430b66e3a11d9f55b98549caf0ffeb42a005da851b316eac7b", Quality::Close},
        {"ma7", "M7_EmuHw.dll", "1.8.0.1", "61ab47de89243aaca5fd3005c0b76e99ed6a118cbb8f27e60ccd01340734e136", Quality::Old},
        {"ma7", "M7_EmuHw.dll", "1.10.0.0", "d1aec3bbc9bbb0ec78982ea7ea4ed8682f9a99de9eb7d48e5a1dc7ca47820165", Quality::Close},
        {"ma7", "M7_EmuHw.dll", "1.11.0.0", "d51821e473d4f4846582d5ed71c0b999fa27542017b77dbeb98bad33fe268ed2", Quality::Close},
        {"ma7", "M7_EmuHw.dll", "1.12.0.0", "9943a62862e20ff0bf1deb235060c8f56d91e62c6fde952182f5a231d5720e43", Quality::Reference},
        {"ma7", "M7_EmuSmw7.dll", "1.1.0.0", "e8aaf55289cab3aef9fa088b8ea759d0329f6e11f0d6d5b4081fb86b1eec0d80", Quality::Old},
        {"ma7", "M7_EmuSmw7.dll", "1.3.0.0", "9e032c141a3dc281d96578f1a065640cc8b7f669fc52553140215f40f5745df4", Quality::Close},
        {"ma7", "M7_EmuSmw7.dll", "1.5.0.0", "58b02ee7f42d39865790aa52a26d7308ec173c9a3ba1f42abfa000e29194cc5c", Quality::Close},
        {"ma7", "M7_EmuSmw7.dll", "1.6.0.2", "0c9024ea228274d04dc1f431d307837a9e17ab634303cecefe2d5a44cb8453ff", Quality::Reference},
    };
    return table;
}

const KnownBuild* lookup(const std::vector<KnownBuild>& table, const std::string& file, const std::string& sha256) {
    for (const KnownBuild& b : table)
        if (sameName(file, b.file) && sha256 == b.sha256) return &b;
    return nullptr;
}

bool engineFiles(const std::string& engine, std::string* chip, std::string* middleware) {
    if (engine == "ma5") {
        *chip = "M5_EmuHw.dll";
        *middleware = "M5_EmuSmw5.dll";
        return true;
    }
    if (engine == "ma7") {
        *chip = "M7_EmuHw.dll";
        *middleware = "M7_EmuSmw7.dll";
        return true;
    }
    return false;
}

EngineFile examine(const std::string& path, const std::vector<KnownBuild>& table) {
    EngineFile f;
    f.path = path;
    f.file = platform::baseName(path);
    f.engine = engineOfFile(f.file);
    std::vector<std::uint8_t> bytes;
    if (!platform::readFile(path, &bytes, nullptr, kMaxEngineFile)) return f;
    f.sha256 = sha256Hex(bytes.data(), bytes.size());
    // a file that is no whole DLL is not given to the system's version reader (Wine's stops for ever on some)
    const std::vector<std::string> names = exportNames(core::ByteSpan(bytes));
    if (!names.empty()) f.version = fileVersion(path);
    const KnownBuild* known = lookup(table, f.file, f.sha256);
    f.quality = known != nullptr ? known->quality : Quality::Unknown;
    if (known != nullptr && f.version.empty()) f.version = known->version;
    const char* const* need = requiredExports(f.file);
    if (need != nullptr) {
        f.exportsOk = true;
        for (const char* const* n = need; *n != nullptr; n++)
            if (std::find(names.begin(), names.end(), std::string(*n)) == names.end()) f.exportsOk = false;
    }
    return f;
}

const char* placeName(PlaceKind kind) {
    switch (kind) {
        case PlaceKind::Beside: return "beside the program";
        case PlaceKind::AppData: return "in the user's application data";
        case PlaceKind::Environment: return "where EDIFON_ENGINES_DIR points";
        case PlaceKind::InstalledTool: return "in an installed Yamaha tool";
        case PlaceKind::ProgramFiles: return "under Program Files";
        default: return "in a folder that was named";
    }
}

Quality EnginePair::quality() const {
    return qualityRank(chip.quality) >= qualityRank(middleware.quality) ? chip.quality : middleware.quality;
}

bool EnginePair::usable(bool allowUnknown) const {
    if (!chip.exportsOk || !middleware.exportsOk) return false;
    const Quality q = quality();
    if (q == Quality::Unsteady) return false;
    if (q == Quality::Unknown) return allowUnknown;
    return true;
}

std::vector<Place> standardPlaces() {
    std::vector<Place> places;
    addPlace(&places, PlaceKind::Beside, platform::join(platform::exeDirectory(), "engines"), std::string(), 1);
    const std::string data = platform::appDataDir();
    if (!data.empty()) addPlace(&places, PlaceKind::AppData, platform::join(data, "engines"), std::string(), 1);
    addPlace(&places, PlaceKind::Environment, environment(L"EDIFON_ENGINES_DIR"), std::string(), 1);
    msiPlaces(&places);
    uninstallPlaces(&places);
    // the folder Yamaha's installers default to, in both views of Program Files on a 64-bit Windows
    const std::string programs[] = {shellFolder(CSIDL_PROGRAM_FILES), environment(L"ProgramW6432"), environment(L"ProgramFiles(x86)")};
    for (const std::string& p : programs)
        if (!p.empty()) addPlace(&places, PlaceKind::ProgramFiles, platform::join(p, "YAMAHA"), std::string(), 4);
    return places;
}

FindResult find(const FindOptions& options, const std::atomic<bool>* cancel, FindProgress* progress, platform::Mutex* progressLock) {
    const std::vector<KnownBuild>& table = options.table != nullptr ? *options.table : knownBuilds();
    Search s{options, table, cancel, progress, progressLock, FindResult(), {}, {}};
    std::vector<Place> places = options.standard ? standardPlaces() : std::vector<Place>();
    for (const Place& p : options.places) places.push_back(p);
    for (std::size_t i = 0; i < places.size(); i++) {
        s.result.searched.push_back(places[i]);
        s.walk(places[i].path, places[i].depth, (int)i);
        if (s.result.cancelled) break;
    }
    // pair the files folder by folder
    std::vector<bool> used(s.files.size(), false);
    for (std::size_t i = 0; i < s.files.size(); i++) {
        if (used[i] || !isChipFile(s.files[i].first.file)) continue;
        const EngineFile& chip = s.files[i].first;
        for (std::size_t j = 0; j < s.files.size(); j++) {
            const EngineFile& other = s.files[j].first;
            if (used[j] || j == i || isChipFile(other.file) || other.engine != chip.engine) continue;
            if (lower(platform::dirName(other.path)) != lower(platform::dirName(chip.path))) continue;
            EnginePair pair;
            pair.engine = chip.engine;
            pair.folder = platform::dirName(chip.path);
            pair.chip = chip;
            pair.middleware = other;
            pair.place = places[(std::size_t)s.files[i].second];
            s.result.pairs.push_back(pair);
            used[i] = used[j] = true;
            break;
        }
    }
    for (std::size_t i = 0; i < s.files.size(); i++)
        if (!used[i]) s.result.lonely.push_back(s.files[i].first);
    std::stable_sort(s.result.pairs.begin(), s.result.pairs.end(), [](const EnginePair& a, const EnginePair& b) {
        if (a.engine != b.engine) return a.engine < b.engine;
        return qualityRank(a.quality()) < qualityRank(b.quality());
    });
    s.report(std::string());
    return s.result;
}

std::vector<EnginePair> bestPairs(const FindResult& result, bool allowUnknown) {
    std::vector<EnginePair> best;
    for (const EnginePair& p : result.pairs) {
        if (!p.usable(allowUnknown)) continue;
        bool have = false;
        for (const EnginePair& b : best) have = have || b.engine == p.engine;
        if (!have) best.push_back(p);  // pairs are sorted best first within an engine
    }
    return best;
}

// --- Finder ---------------------------------------------------------------------------------------------------------

Finder::~Finder() {
    cancel();
    thread_.join();
}

bool Finder::start(const FindOptions& options) {
    if (running_.load()) return false;
    thread_.join();
    cancel_.store(false);
    {
        platform::LockGuard guard(lock_);
        result_ = FindResult();
        progress_ = FindProgress();
    }
    running_.store(true);
    if (!thread_.start([this, options] {
            FindResult r = find(options, &cancel_, &progress_, &lock_);
            {
                platform::LockGuard guard(lock_);
                result_ = r;
            }
            running_.store(false);
        }, "engine search")) {
        running_.store(false);
        return false;
    }
    return true;
}

void Finder::cancel() { cancel_.store(true); }
bool Finder::running() const { return running_.load(); }

FindProgress Finder::progress() const {
    platform::LockGuard guard(lock_);
    return progress_;
}

void Finder::stop() {
    cancel();
    thread_.join();
}

FindResult Finder::result() const {
    platform::LockGuard guard(lock_);
    return running_.load() ? FindResult() : result_;
}

// --- installing -----------------------------------------------------------------------------------------------------

std::string stepText(const Step& step) {
    std::string out;
    const std::string& m = step.message;
    for (std::size_t i = 0; i < m.size(); i++) {
        if (m[i] == '{') {
            std::size_t j = i + 1, index = 0;
            bool digits = false;
            while (j < m.size() && m[j] >= '0' && m[j] <= '9') {
                index = index * 10 + (std::size_t)(m[j] - '0');
                j++;
                digits = true;
            }
            if (digits && j < m.size() && m[j] == '}' && index < step.args.size()) {
                out += step.args[index];
                i = j;
                continue;
            }
        }
        out += m[i];
    }
    return out;
}

namespace {

Step step(core::Severity severity, const char* code, const char* message, std::vector<std::string> args) {
    Step s;
    s.severity = severity;
    s.code = code;
    s.message = message;
    s.args = std::move(args);
    return s;
}

bool canWrite(const std::string& folder) {
    if (!platform::makeDirs(folder, nullptr)) return false;
    const std::string probe = platform::join(folder, "edifon-write-test.tmp");
    const std::uint8_t byte = 0;
    if (!platform::writeFileAtomic(probe, &byte, 1, nullptr)) return false;
    platform::removeFile(probe, nullptr);
    return true;
}

// The file in which consent was kept beside the DLLs before review 5; removed when found, never read.
const char kOldAccepted[] = "accepted.txt";

// What the user agreed to for the pair now in folder: the reference needs nothing, any other build is recorded with
// both hashes in the user's registry (consent.h). False when it could not be recorded.
bool recordChoice(const std::string& folder, const std::string& engine, const EnginePair& pair, Quality q) {
    platform::removeFile(platform::join(folder, kOldAccepted), nullptr);
    if (q == Quality::Reference) return consent::forget(folder, engine);
    return consent::record(folder, engine, pair.chip.sha256, pair.middleware.sha256);
}

}  // namespace

std::string installRoot(Step* reason) {
    const std::string beside = platform::join(platform::exeDirectory(), "engines");
    if (canWrite(beside)) {
        if (reason != nullptr) *reason = step(core::Severity::Note, "engine.install.root", "The engines go into {0}, beside the program.", {beside});
        return beside;
    }
    const std::string data = platform::appDataDir();
    const std::string there = data.empty() ? std::string() : platform::join(data, "engines");
    if (reason != nullptr)
        *reason = step(core::Severity::Note, "engine.install.root-appdata",
                       "The program's folder {0} cannot be written to, so the engines go into {1}.", {platform::exeDirectory(), there});
    return there;
}

InstallResult install(const std::vector<EnginePair>& pairs, const InstallOptions& options) {
    InstallResult res;
    const std::vector<KnownBuild>& table = options.table != nullptr ? *options.table : knownBuilds();
    if (options.root.empty()) {
        Step why;
        res.root = installRoot(&why);
        res.steps.push_back(why);
    } else {
        res.root = options.root;
    }
    if (res.root.empty()) {
        res.steps.push_back(step(core::Severity::Error, "engine.install.no-folder", "There is no folder the engines could be installed into.", {}));
        return res;
    }
    if (pairs.empty()) {
        res.steps.push_back(step(core::Severity::Error, "engine.install.nothing", "No engine was given to install.", {}));
        return res;
    }
    res.ok = true;
    for (const EnginePair& p : pairs) {
        const std::string title = p.engine == "ma7" ? "MA-7" : "MA-5";
        if (!p.chip.exportsOk || !p.middleware.exportsOk) {
            res.steps.push_back(step(core::Severity::Error, "engine.install.no-exports",
                                     "The files in {0} do not offer what Edifon calls, so they are not an engine it can use.", {p.folder}));
            res.ok = false;
            continue;
        }
        const Quality q = p.quality();
        if (q == Quality::Unsteady) {
            res.steps.push_back(step(core::Severity::Error, "engine.install.unsteady",
                                     "The {0} engine in {1} ({2}) gives a different sound on every run, so Edifon does not use it.",
                                     {title, p.folder, p.chip.version}));
            res.ok = false;
            continue;
        }
        if (q == Quality::Unknown && !options.allowUnknown) {
            res.steps.push_back(step(core::Severity::Error, "engine.install.unknown",
                                     "The {0} engine in {1} is a build Edifon does not know. It is installed only when you agree to try it.",
                                     {title, p.folder}));
            res.ok = false;
            continue;
        }
        const std::string target = platform::join(res.root, p.engine);
        // what is there already, and whether it is better
        const EngineFile haveChip = examine(platform::join(target, p.chip.file), table);
        const EngineFile haveMid = examine(platform::join(target, p.middleware.file), table);
        if (!haveChip.sha256.empty() && !haveMid.sha256.empty()) {
            if (haveChip.sha256 == p.chip.sha256 && haveMid.sha256 == p.middleware.sha256) {
                res.steps.push_back(step(core::Severity::Note, "engine.install.same", "The {0} engine in {1} is already this build.", {title, target}));
                // the user chose this build now: it plays from now on (review 5: it was "installed" but still refused)
                if (!recordChoice(target, p.engine, p, q)) {
                    res.steps.push_back(step(core::Severity::Error, "engine.install.no-consent", "Edifon could not record that the {0} engine may play.", {title}));
                    res.ok = false;
                }
                continue;
            }
            EnginePair have;
            have.chip = haveChip;
            have.middleware = haveMid;
            if (have.usable(true) && qualityRank(have.quality()) < qualityRank(q)) {
                res.steps.push_back(step(core::Severity::Note, "engine.install.kept",
                                         "The {0} engine in {1} ({2}) is better than the one in {3} ({4}), so it was kept.",
                                         {title, target, qualityName(have.quality()), p.folder, qualityName(q)}));
                // consent goes only to what the user chose (review 6): the reference needs none; another build that is
                // there already plays only if the user agreed to it before
                if (have.quality() == Quality::Reference) {
                    recordChoice(target, p.engine, have, Quality::Reference);
                } else if (!userAccepted(target, p.engine)) {
                    res.steps.push_back(step(core::Severity::Warning, "engine.install.kept-not-chosen",
                                             "It plays only when you choose it: tick it in the list and use it.", {}));
                    res.ok = false;
                }
                continue;
            }
        }
        std::string error;
        if (!platform::makeDirs(target, &error)) {
            res.steps.push_back(step(core::Severity::Error, "engine.install.cannot-write", "Edifon could not write to {0}: {1}", {target, error}));
            res.ok = false;
            continue;
        }
        // both files are written beside their final names first and checked; only then do they replace anything
        bool good = true;
        for (const EngineFile* f : {&p.chip, &p.middleware}) {
            std::vector<std::uint8_t> bytes;
            const std::string temp = platform::join(target, f->file + ".new");
            if (!platform::readFile(f->path, &bytes, &error, kMaxEngineFile) || sha256Hex(bytes.data(), bytes.size()) != f->sha256) {
                res.steps.push_back(step(core::Severity::Error, "engine.install.changed",
                                         "{0} could not be read again, or it changed since it was found.", {f->path}));
                good = false;
                break;
            }
            std::vector<std::uint8_t> back;
            if (!platform::writeFileAtomic(temp, bytes, &error) || !platform::readFile(temp, &back, &error, kMaxEngineFile) ||
                sha256Hex(back.data(), back.size()) != f->sha256) {
                res.steps.push_back(step(core::Severity::Error, "engine.install.copy-failed", "The copy of {0} in {1} is not right: {2}", {f->file, target, error}));
                good = false;
                break;
            }
        }
        if (good) {
            // the old pair moves aside first and comes back if the new one cannot be put in whole: never half a pair
            const EngineFile* files[2] = {&p.chip, &p.middleware};
            bool moved[2] = {false, false}, placed[2] = {false, false};
            for (int i = 0; i < 2 && good; i++) {
                const std::string final = platform::join(target, files[i]->file), old = final + ".old";
                platform::removeFile(old, nullptr);
                if (platform::fileExists(final)) {
                    if (!platform::renameFile(final, old, &error)) good = false;
                    else moved[i] = true;
                }
                if (good && !platform::renameFile(final + ".new", final, &error)) good = false;
                else if (good) placed[i] = true;
            }
            bool keepOld[2] = {false, false};
            if (!good) {
                res.steps.push_back(step(core::Severity::Error, "engine.install.cannot-write", "Edifon could not write to {0}: {1}", {target, error}));
                for (int i = 0; i < 2; i++) {
                    const std::string final = platform::join(target, files[i]->file);
                    if (placed[i]) platform::removeFile(final, nullptr);
                    if (moved[i] && !platform::renameFile(final + ".old", final, nullptr)) {
                        // the previous file could not be put back: it stays as .old, never deleted (review 6)
                        keepOld[i] = true;
                        res.steps.push_back(step(core::Severity::Error, "engine.install.restore-failed",
                                                 "The previous {0} could not be put back; it is kept as {1}.", {files[i]->file, final + ".old"}));
                    }
                }
            }
            for (int i = 0; i < 2; i++)
                if (!keepOld[i]) platform::removeFile(platform::join(target, files[i]->file) + ".old", nullptr);
        }
        for (const EngineFile* f : {&p.chip, &p.middleware}) platform::removeFile(platform::join(target, f->file + ".new"), nullptr);
        if (!good) {
            res.ok = false;
            continue;
        }
        if (!recordChoice(target, p.engine, p, q)) {
            res.steps.push_back(step(core::Severity::Error, "engine.install.no-consent", "Edifon could not record that the {0} engine may play.", {title}));
            res.ok = false;
        }
        res.installed.push_back(p.engine);
        res.steps.push_back(step(core::Severity::Note, "engine.install.copied", "The {0} engine ({1} {2}, {3} {4}) was copied from {5} to {6}.",
                                 {title, p.chip.file, p.chip.version, p.middleware.file, p.middleware.version, p.folder, target}));
        if (q == Quality::Close)
            res.steps.push_back(step(core::Severity::Note, "engine.install.close",
                                     "It is not Edifon's reference build but plays the same, or differs on a few tones very quietly.", {}));
        else if (q == Quality::Old)
            res.steps.push_back(step(core::Severity::Warning, "engine.install.old",
                                     "It is an older build: some tones sound audibly different from the reference build.", {}));
        else if (q == Quality::Unknown)
            res.steps.push_back(step(core::Severity::Warning, "engine.install.unknown-used",
                                     "It is a build Edifon does not know; how it plays was never measured.", {}));
    }
    return res;
}

InstallResult installFrom(const std::vector<std::string>& paths, const InstallOptions& options) {
    FindOptions fo;
    fo.standard = false;
    fo.table = options.table;
    for (const std::string& path : paths) {
        Place p;
        p.kind = PlaceKind::UserFolder;
        if (platform::dirExists(path)) {
            p.path = path;
            p.depth = 6;
        } else if (platform::fileExists(path)) {
            p.path = platform::dirName(path);  // the partner lies beside it
            p.depth = 0;
        } else {
            continue;
        }
        fo.places.push_back(p);
    }
    const FindResult found = find(fo);
    const std::vector<EnginePair> best = bestPairs(found, options.allowUnknown);
    if (best.empty()) {
        InstallResult res;
        for (const EngineFile& f : found.lonely) {
            std::string chip, middleware;
            engineFiles(f.engine, &chip, &middleware);
            res.steps.push_back(step(core::Severity::Error, "engine.install.incomplete", "{0} is in {1}, but {2} is not beside it.",
                                     {f.file, platform::dirName(f.path), sameName(f.file, chip) ? middleware : chip}));
        }
        for (const EnginePair& p : found.pairs) {
            InstallResult one = install({p}, options);  // says why it cannot be used
            for (const Step& s : one.steps)
                if (s.severity == core::Severity::Error) res.steps.push_back(s);
        }
        if (res.steps.empty())
            res.steps.push_back(step(core::Severity::Error, "engine.install.nothing", "No engine files were found in what was given.", {}));
        return res;
    }
    return install(best, options);
}

bool userAccepted(const std::string& engineFolder, const std::string& engine) {
    std::string chip, middleware, chipSha, middlewareSha;
    if (!engineFiles(engine, &chip, &middleware)) return false;
    if (!consent::lookup(engineFolder, engine, &chipSha, &middlewareSha)) return false;
    const std::string wanted[2] = {chipSha, middlewareSha};
    const std::string names[2] = {chip, middleware};
    for (int i = 0; i < 2; i++) {
        std::vector<std::uint8_t> bytes;
        if (!platform::readFile(platform::join(engineFolder, names[i]), &bytes, nullptr, kMaxEngineFile)) return false;
        if (sha256Hex(bytes.data(), bytes.size()) != wanted[i]) return false;
    }
    return true;
}

std::vector<EngineState> state(const std::vector<KnownBuild>* tableIn) {
    const std::vector<KnownBuild>& table = tableIn != nullptr ? *tableIn : knownBuilds();
    std::vector<EngineState> out;
    std::vector<Place> roots;
    addPlace(&roots, PlaceKind::Beside, platform::join(platform::exeDirectory(), "engines"), std::string(), 1);
    const std::string data = platform::appDataDir();
    if (!data.empty()) addPlace(&roots, PlaceKind::AppData, platform::join(data, "engines"), std::string(), 1);
    addPlace(&roots, PlaceKind::Environment, environment(L"EDIFON_ENGINES_DIR"), std::string(), 1);
    for (const char* engine : {"ma5", "ma7"}) {
        EngineState st;
        st.engine = engine;
        std::string chip, middleware;
        engineFiles(engine, &chip, &middleware);
        for (const Place& r : roots) {
            const std::string folder = platform::join(r.path, engine);
            if (!platform::fileExists(platform::join(folder, chip)) || !platform::fileExists(platform::join(folder, middleware))) continue;
            st.folder = folder;
            st.place = r;
            st.chip = examine(platform::join(folder, chip), table);
            st.middleware = examine(platform::join(folder, middleware), table);
            EnginePair p;
            p.chip = st.chip;
            p.middleware = st.middleware;
            st.quality = p.quality();
            const bool usable = p.usable(true);
            const bool accepted = st.quality == Quality::Reference || userAccepted(folder, engine);
            st.playable = usable && accepted;
            st.needsConsent = usable && !accepted;
            break;  // the engine host takes the first folder that has both files
        }
        out.push_back(st);
    }
    return out;
}

}  // namespace edifon::engine::setup
