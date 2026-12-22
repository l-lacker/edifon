#include "engine/setup_places.h"

#include "engine/consent.h"

#include <windows.h>

#include <shlobj.h>

#include "platform/path.h"
#include "platform/win32_util.h"

namespace edifon::engine::setup::detail {

std::string environment(const char* name) {
    wchar_t buf[2048];
    const DWORD n = GetEnvironmentVariableW(platform::widen(name).c_str(), buf, 2048);
    if (n == 0 || n >= 2048) return std::string();
    return platform::narrow(std::wstring(buf, n));
}

namespace {

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

bool sameName(const std::string& a, const std::string& b) { return lower(a) == lower(b); }

void add(std::vector<Place>* out, PlaceKind kind, const std::string& path, const std::string& product, int depth) {
    Place p;
    p.kind = kind;
    p.path = path;
    p.product = product;
    p.depth = depth;
    out->push_back(p);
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
            if (st == 3 /* INSTALLSTATE_LOCAL */) add(out, PlaceKind::InstalledTool, platform::dirName(platform::narrow(path)), c.product, 0);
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
            if (!product.empty()) add(out, PlaceKind::InstalledTool, regString(entry, L"InstallLocation"), product, 3);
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

}  // namespace

std::vector<Place> toolPlaces() {
    std::vector<Place> places;
    msiPlaces(&places);
    uninstallPlaces(&places);
    // the folder Yamaha's installers default to, in both views of Program Files on a 64-bit Windows
    const std::string programs[] = {shellFolder(CSIDL_PROGRAM_FILES), environment("ProgramW6432"), environment("ProgramFiles(x86)")};
    for (const std::string& p : programs)
        if (!p.empty()) add(&places, PlaceKind::ProgramFiles, platform::join(p, "YAMAHA"), std::string(), 4);
    return places;
}

}  // namespace edifon::engine::setup::detail
