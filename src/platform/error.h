// Turns a Windows error code into a sentence for logs and messages.
#pragma once
#include <string>

namespace edifon::platform {

// "Access is denied. (error 5)", in the language of the system. Never empty.
std::string systemErrorText(unsigned long code);

}  // namespace edifon::platform
