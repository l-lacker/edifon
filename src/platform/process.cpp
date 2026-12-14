#include "platform/process.h"

#include "platform/error.h"
#include "platform/path.h"
#include "platform/time.h"
#include "platform/win32_util.h"

#include <windows.h>

namespace edifon::platform {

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
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof sa;
    sa.bInheritHandle = TRUE;
    HANDLE readEnd = nullptr, writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &sa, 0)) {
        if (error) *error = "cannot create a pipe: " + systemErrorText(GetLastError());
        return false;
    }
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);

    ProcessOptions po = options;
    po.redirectStd = true;
    po.stdOut = writeEnd;
    po.stdErr = writeEnd;
    Process child;
    const bool started = child.start(exePath, args, po, error);
    // Our copy of the write end must go, or the pipe never reports that the child is done.
    CloseHandle(writeEnd);
    if (!started) {
        CloseHandle(readEnd);
        return false;
    }

    const std::int64_t deadline = monotonicMicros() + (std::int64_t)timeoutMs * 1000;
    bool timedOut = false;
    char buf[4096];
    for (;;) {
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
        if (timeoutMs != 0xFFFFFFFFu && monotonicMicros() >= deadline) {
            child.kill(1);
            timedOut = true;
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
