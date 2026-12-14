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

// Marks a top-level window as the one that takes forwarded files.
void markInstanceWindow(void* hwnd);

// Finds the marked top-level window of the class, waiting up to waitMs for it to appear (the first copy may still
// be starting), brings it to the front when it is visible and sends it the path (UTF-8; empty means "only come to
// the front"). True when the window took the message.
bool forwardToInstance(const std::string& windowClass, const std::string& path, int waitMs);

// For the receiving window's WM_COPYDATA: true, with the path, when lParam is a forwarded path. Anything else
// (another sender's data, a wrong size, a broken text) gives false.
bool readForwardedPath(const void* copyData, std::string* path);

}  // namespace edifon::platform
