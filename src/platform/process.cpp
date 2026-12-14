#include "platform/process.h"

#include "platform/error.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/time.h"
#include "platform/win32_util.h"

#include <windows.h>

namespace edifon::platform {

namespace {

// A child started with handle inheritance gets every inheritable handle of this process, including the pipe ends
// another thread is just handing to its own child. Such a stray copy keeps a pipe open for as long as the wrong
// child lives. So inheritable handles are made inheritable only under this lock, and children start under it.
Mutex& inheritLock() {
    static Mutex m;
    return m;
}

}  // namespace

std::string quoteArgument(const std::string& argument) {
    if (!argument.empty() && argument.find_first_of(" \t\n\v\"") == std::string::npos) return argument;
    // The rules of the C run time: backslashes only matter in front of a quote (or the closing quote), where they
    // are doubled, and a quote inside gets one more backslash.
    std::string out = "\"";
    size_t backslashes = 0;
    for (char c : argument) {
        if (c == '\\') {
            backslashes++;
            continue;
        }
        if (c == '"') {
            out.append(backslashes * 2 + 1, '\\');
            out += '"';
        } else {
            out.append(backslashes, '\\');
            out += c;
        }
        backslashes = 0;
    }
    out.append(backslashes * 2, '\\');
    out += '"';
    return out;
}

std::string buildCommandLine(const std::string& exePath, const std::vector<std::string>& args) {
    // The program name is always quoted: it is parsed by simpler rules than the arguments.
    std::string line = "\"" + exePath + "\"";
    for (const std::string& a : args) {
        line += ' ';
        line += quoteArgument(a);
    }
    return line;
}

bool Process::start(const std::string& exePath, const std::vector<std::string>& args, const ProcessOptions& options, std::string* error) {
    close();
    const std::string line = buildCommandLine(exePath, args);
    if (line.size() >= 32000) {
        if (error) *error = "the command line is too long";
        return false;
    }
    std::wstring wline = widen(line);
    wline.push_back(L'\0');  // CreateProcess may write into the buffer
    const std::wstring wexe = widen(exePath);
    const bool hasFolder = exePath.find_first_of("\\/") != std::string::npos;
    const std::wstring wdir = options.workingDir.empty() ? std::wstring() : widen(options.workingDir);

    STARTUPINFOW si = {};
    si.cb = sizeof si;
    BOOL inherit = options.inheritHandles ? TRUE : FALSE;
    if (options.redirectStd || options.stdIn || options.stdOut || options.stdErr) {
        si.dwFlags |= STARTF_USESTDHANDLES;
        si.hStdInput = (HANDLE)options.stdIn;
        si.hStdOutput = (HANDLE)options.stdOut;
        si.hStdError = (HANDLE)options.stdErr;
        inherit = TRUE;
    }
    PROCESS_INFORMATION pi = {};
    LockGuard lock(inheritLock());
    const BOOL ok = CreateProcessW(hasFolder ? wexe.c_str() : nullptr, &wline[0], nullptr, nullptr, inherit, CREATE_NO_WINDOW, nullptr,
                                   wdir.empty() ? nullptr : wdir.c_str(), &si, &pi);
    if (!ok) {
        if (error) *error = "cannot start " + exePath + ": " + systemErrorText(GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    handle_ = pi.hProcess;
    id_ = pi.dwProcessId;
    return true;
}

bool Process::wait(unsigned timeoutMs) {
    if (!handle_) return true;
    return WaitForSingleObject(handle_, timeoutMs) == WAIT_OBJECT_0;
}

bool Process::isRunning() { return handle_ && !wait(0); }

void Process::kill(unsigned exitCode) {
    if (handle_) TerminateProcess(handle_, exitCode);
}

bool Process::exitCode(unsigned long* code) {
    if (!handle_ || !wait(0)) return false;
    DWORD c = 0;
    if (!GetExitCodeProcess(handle_, &c)) return false;
    if (code) *code = c;
    return true;
}

void Process::close() {
    if (handle_) CloseHandle(handle_);
    handle_ = nullptr;
    id_ = 0;
}

bool runCapture(const std::string& exePath, const std::vector<std::string>& args, const ProcessOptions& options,
                std::string* output, unsigned long* exitCode, unsigned timeoutMs, std::string* error, std::size_t maxOutput) {
    if (output) output->clear();
    // Both ends start out private; only the child's end becomes inheritable, and only while the child is started.
    HANDLE readEnd = nullptr, writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, nullptr, 0)) {
        if (error) *error = "cannot create a pipe: " + systemErrorText(GetLastError());
        return false;
    }

    ProcessOptions po = options;
    po.redirectStd = true;
    po.stdOut = writeEnd;
    po.stdErr = writeEnd;
    Process child;
    bool started = false;
    {
        LockGuard lock(inheritLock());
        if (SetHandleInformation(writeEnd, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT)) {
            started = child.start(exePath, args, po, error);
        } else if (error) {
            *error = "cannot pass a pipe to " + exePath + ": " + systemErrorText(GetLastError());
        }
        // Our copy of the write end must go, or the pipe never reports that the child is done.
        CloseHandle(writeEnd);
    }
    if (!started) {
        CloseHandle(readEnd);
        return false;
    }

    const std::int64_t deadline = monotonicMicros() + (std::int64_t)timeoutMs * 1000;
    bool timedOut = false;
    char buf[4096];
    for (;;) {
        // Checked on every pass: a child that writes without a pause never lets the loop reach an idle moment.
        if (timeoutMs != kInfinite && monotonicMicros() >= deadline) {
            child.kill(1);
            timedOut = true;
            break;
        }
        DWORD available = 0;
        if (!PeekNamedPipe(readEnd, nullptr, 0, nullptr, &available, nullptr)) break;  // every writer has gone
        if (available > 0) {
            DWORD got = 0;
            const DWORD want = available < sizeof buf ? available : (DWORD)sizeof buf;
            if (!ReadFile(readEnd, buf, want, &got, nullptr) || got == 0) break;
            if (output && output->size() < maxOutput) {
                const size_t room = maxOutput - output->size();
                output->append(buf, got < room ? got : (size_t)room);
            }
            continue;
        }
        if (child.wait(0)) {
            // The child is gone; whatever it wrote is already in the pipe, and a last look finds it.
            DWORD rest = 0;
            if (PeekNamedPipe(readEnd, nullptr, 0, nullptr, &rest, nullptr) && rest > 0) continue;
            break;
        }
        Sleep(1);
    }
    CloseHandle(readEnd);
    child.wait(timedOut ? 2000 : 5000);
    if (exitCode) {
        unsigned long c = 0;
        *exitCode = child.exitCode(&c) ? c : 0;
    }
    if (timedOut) {
        if (error) *error = exePath + " did not finish in time";
        return false;
    }
    return true;
}

}  // namespace edifon::platform
