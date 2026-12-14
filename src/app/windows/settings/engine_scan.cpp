#include "app/windows/settings/engine_scan.h"

#include <windows.h>

#include <cstdio>
#include <cstring>

#include "app/windows/settings/sha256.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/win32_util.h"

namespace edifon::app::settings_page {
namespace {

// An engine DLL is about a megabyte; anything far larger is not one and is not read.
const std::size_t kMaxEngineFile = 32u * 1024u * 1024u;

std::string environmentValue(const wchar_t* name) {
    wchar_t buffer[1024];
    const DWORD n = GetEnvironmentVariableW(name, buffer, (DWORD)(sizeof buffer / sizeof buffer[0]));
    if (n == 0 || n >= sizeof buffer / sizeof buffer[0]) return std::string();
    return platform::narrow(std::wstring(buffer, n));
}

// The file version from the version resource ("1.5.5.0"). version.dll is loaded at run time so that the program
// does not have to link it.
std::string fileVersion(const std::string& path) {
    typedef DWORD(WINAPI * SizeFn)(LPCWSTR, LPDWORD);
    typedef BOOL(WINAPI * InfoFn)(LPCWSTR, DWORD, DWORD, LPVOID);
    typedef BOOL(WINAPI * QueryFn)(LPCVOID, LPCWSTR, LPVOID*, PUINT);
    static HMODULE dll = LoadLibraryW(L"version.dll");
    if (dll == nullptr) return std::string();
    SizeFn getSize = (SizeFn)(void*)GetProcAddress(dll, "GetFileVersionInfoSizeW");
    InfoFn getInfo = (InfoFn)(void*)GetProcAddress(dll, "GetFileVersionInfoW");
    QueryFn query = (QueryFn)(void*)GetProcAddress(dll, "VerQueryValueW");
    if (getSize == nullptr || getInfo == nullptr || query == nullptr) return std::string();
    const std::wstring wide = platform::toWidePath(path);
    DWORD ignored = 0;
    const DWORD size = getSize(wide.c_str(), &ignored);
    if (size == 0 || size > 1024u * 1024u) return std::string();
    std::vector<std::uint8_t> data(size);
    if (!getInfo(wide.c_str(), 0, size, data.data())) return std::string();
    VS_FIXEDFILEINFO* fixed = nullptr;
    UINT fixedSize = 0;
    if (!query(data.data(), L"\\", (LPVOID*)&fixed, &fixedSize) || fixed == nullptr || fixedSize < sizeof(VS_FIXEDFILEINFO)) return std::string();
    char text[48];
    std::snprintf(text, sizeof text, "%u.%u.%u.%u", (unsigned)HIWORD(fixed->dwFileVersionMS), (unsigned)LOWORD(fixed->dwFileVersionMS),
                  (unsigned)HIWORD(fixed->dwFileVersionLS), (unsigned)LOWORD(fixed->dwFileVersionLS));
    return text;
}

const char* referenceHash(const std::string& engine, const std::string& file) {
    for (const ReferenceFile& r : referenceFiles())
        if (engine == r.engine && file == r.file) return r.sha256;
    return nullptr;
}

}  // namespace

const std::vector<ReferenceFile>& referenceFiles() {
    // tools/engines.manifest, which tools/fetch-engines checks the copied files against
    static const std::vector<ReferenceFile> files = {
        {"ma5", "M5_EmuHw.dll", "953a01844c11b092e40f453886be857259266e231123eb87a3dfc49267ebff51"},
        {"ma5", "M5_EmuSmw5.dll", "76630ad519f0e357c7ce39254feb0e2342bc7995b9f5727220d4e024fbd6d299"},
        {"ma7", "M7_EmuHw.dll", "9943a62862e20ff0bf1deb235060c8f56d91e62c6fde952182f5a231d5720e43"},
        {"ma7", "M7_EmuSmw7.dll", "0c9024ea228274d04dc1f431d307837a9e17ab634303cecefe2d5a44cb8453ff"},
    };
    return files;
}

bool EngineState::complete() const {
    for (const EngineFile& f : files)
        if (!f.found) return false;
    return !files.empty();
}

bool EngineState::reference() const {
    for (const EngineFile& f : files)
        if (!f.found || !f.reference) return false;
    return !files.empty();
}

EngineScan scanEngines() {
    EngineScan scan;
    scan.done = true;
    scan.exeCandidate = platform::join(platform::exeDirectory(), "engines");
    scan.envValue = environmentValue(L"EDIFON_ENGINES_DIR");
    if (!scan.envValue.empty() && platform::dirExists(scan.envValue)) {
        scan.folder = scan.envValue;
        scan.fromEnvironment = true;
    } else if (platform::dirExists(scan.exeCandidate)) {
        scan.folder = scan.exeCandidate;
    }
    const char* names[2] = {"ma5", "ma7"};
    for (const char* name : names) {
        EngineState e;
        e.name = name;
        e.folder = scan.folder.empty() ? std::string() : platform::join(scan.folder, name);
        for (const ReferenceFile& r : referenceFiles()) {
            if (std::strcmp(r.engine, name) != 0) continue;
            EngineFile f;
            f.name = r.file;
            if (!e.folder.empty()) {
                f.path = platform::join(e.folder, r.file);
                f.found = platform::fileExists(f.path);
            }
            if (f.found) {
                f.version = fileVersion(f.path);
                std::vector<std::uint8_t> bytes;
                if (platform::readFile(f.path, &bytes, &f.error, kMaxEngineFile)) {
                    const char* want = referenceHash(name, r.file);
                    f.reference = want != nullptr && sha256Hex(bytes.data(), bytes.size()) == want;
                }
            }
            e.files.push_back(f);
        }
        scan.engines.push_back(e);
    }
    return scan;
}

bool parseManifestLine(const std::string& line, std::string* engine, std::string* file, std::string* sha256) {
    std::vector<std::string> fields;
    std::size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r' || line[i] == '\n')) i++;
        if (i >= line.size()) break;
        if (fields.empty() && line[i] == '#') return false;
        const std::size_t start = i;
        while (i < line.size() && line[i] != ' ' && line[i] != '\t' && line[i] != '\r' && line[i] != '\n') i++;
        fields.push_back(line.substr(start, i - start));
    }
    if (fields.size() != 4) return false;
    *engine = fields[0];
    *file = fields[2];
    *sha256 = fields[3];
    return true;
}

}  // namespace edifon::app::settings_page
