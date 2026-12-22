// The user's consent to play an engine build that is not Edifon's reference build, and the Windows DLLs the engine
// code loads for itself.
//
// Consent lives in the user's own part of the registry (HKEY_CURRENT_USER\Software\Edifon\EngineConsent), never
// beside the DLLs: a file next to them could be put there by whatever put the DLLs there (review 5). It is kept per
// engine folder and engine, as the SHA-256 of both files; the engine host loads a build outside the manifest only when
// its own hashes, taken through the handles it loads the files by, are the ones consented to. EDIFON_CONSENT_KEY (a
// key under HKEY_CURRENT_USER) replaces the key, so that tests never touch the user's own. Elsewhere than on Windows
// consent is a text file in the user's folder for the program, and EDIFON_CONSENT_KEY names another file.
#pragma once
#include <string>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace edifon::engine::consent {

// The engine folder as a key: normalised, without a trailing separator, and lower-case on Windows.
std::string folderKey(const std::string& folder);
bool record(const std::string& folder, const std::string& engine, const std::string& chipSha256, const std::string& middlewareSha256);
bool forget(const std::string& folder, const std::string& engine);
// The consented hashes for the folder and engine; false when there are none.
bool lookup(const std::string& folder, const std::string& engine, std::string* chipSha256, std::string* middlewareSha256);

}  // namespace edifon::engine::consent

namespace edifon::engine {

#if defined(_WIN32)
// A DLL of Windows by its full path in the system folder, never by its bare name (a DLL of that name beside the
// program would be taken first). nullptr when it cannot be loaded.
HMODULE loadSystemDll(const wchar_t* name);
// The file version of a file ("1.5.5.0"), through version.dll loaded as above; empty when it has none.
std::string fileVersionOf(const std::wstring& path);
#else
// The same, read from the file's own version resource.
std::string fileVersionOf(const std::string& path);
#endif

}  // namespace edifon::engine
