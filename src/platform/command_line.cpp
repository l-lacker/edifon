// The command line of a new process as one string, by the rules of the Windows C run time. No system calls.
#include "platform/process.h"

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

}  // namespace edifon::platform
