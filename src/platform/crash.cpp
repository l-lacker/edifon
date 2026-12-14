#include "platform/crash.h"

#include <windows.h>

#include <cstdlib>

#if defined(_MSC_VER)
#include <crtdbg.h>
#endif

namespace edifon::platform {

void noErrorDialogs() {
    // no "the program has stopped working" and no "insert a disk" boxes
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    // assert() of the C run time. Also for MinGW: its assert is msvcrt.dll's, which in a program without a console
    // (edifon.exe) shows a message box unless told otherwise.
    _set_error_mode(_OUT_TO_STDERR);
#if defined(_MSC_VER)
    // abort()
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    // the debug run time's own reports (a vector index out of range, heap checks)
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_DEBUG);
#endif
}

}  // namespace edifon::platform
