// One running copy of the workstation. The first copy holds a named mutex and marks its main window; a copy started
// later (Explorer opening a file, say) hands its file to that window with WM_COPYDATA and ends. Hidden and scripted
// runs take no part (the caller decides).
#pragma once
#include <string>

namespace edifon::platform {

// A named mutex held for as long as the object lives.
class InstanceLock {
public:
    InstanceLock() = default;
    InstanceLock(const InstanceLock&) = delete;
    InstanceLock& operator=(const InstanceLock&) = delete;
    ~InstanceLock();

    // True when this object now holds the name; false when another holder exists (in any process of this session,
    // with "Local\\" names) or the mutex could not be made.
    bool claim(const std::string& name);
    bool held() const { return held_; }

private:
    void* handle_ = nullptr;
    bool held_ = false;
};

#if !defined(_WIN32)
// Elsewhere than on Windows the first copy holds a lock on a file and listens on a socket beside it, both in a folder
// only the user can enter. Its loop calls this: true, with the path, when a later copy has sent one.
bool takeForwardedPath(std::string* path);
#endif

#if defined(_WIN32)
// Marks a top-level window as the one that takes forwarded files.
void markInstanceWindow(void* hwnd);
#endif

// Finds the marked top-level window of the class, waiting up to waitMs for it to appear (the first copy may still
// be starting), brings it to the front when it is visible and sends it the path (UTF-8; empty means "only come to
// the front"). True when the window took the message.
// Elsewhere than on Windows the first argument is the name the first copy claimed.
bool forwardToInstance(const std::string& windowClass, const std::string& path, int waitMs);

#if defined(_WIN32)
// For the receiving window's WM_COPYDATA: true, with the path, when lParam is a forwarded path. Anything else
// (another sender's data, a wrong size, a broken text) gives false.
bool readForwardedPath(const void* copyData, std::string* path);
#endif

}  // namespace edifon::platform
