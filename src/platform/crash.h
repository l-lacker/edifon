// Keeping failures off the screen in runs that nobody is watching.
#pragma once
#include <string>

namespace edifon::platform {

// After this call a failed assertion, an abort or a crash of this process writes to standard error and ends the
// process, instead of opening a dialog box that waits for someone to click. For tests, the command line program,
// the engine host, and the workstation when it runs hidden or from a script.
void noErrorDialogs();

// --- crashes in runs a person watches ------------------------------------------------------------------------------

// After this call an unhandled exception (an access violation, a C++ exception nobody catches, abort) writes a report
// into folder (made when needed): crash-<date>-<time>-<process>.txt with the version, the exception and its address,
// and the loaded modules, and a minidump crash-....dmp when dbghelp.dll offers MiniDumpWriteDump (looked up at run
// time). Then the hook of setCrashHook runs, then one plain message box says where the report is, and the process
// ends. Not for hidden or scripted runs: they keep noErrorDialogs().
// showBox false leaves the box out (for the test program's own crash test).
void installCrashHandler(const std::string& folder, const char* version, bool showBox = true);

// Called once, after the report is written and before the box: meant to save a recovery copy of the user's work.
// It runs in a process that has just failed, so it should do little: write a file, no windows, no waiting.
void setCrashHook(void (*hook)());

// The sentence of the box, in the user's language (UTF-8); the folder is added below it. Has an English default.
void setCrashMessage(const std::string& text);

// For tests: writes the report and the minidump for a made-up exception with this code at this address into
// folder, and runs the hook, but shows no box and ends nothing. Returns the path of the text report, or "".
std::string writeCrashReportForTest(const std::string& folder, const char* version, unsigned long code, const void* address);

}  // namespace edifon::platform
