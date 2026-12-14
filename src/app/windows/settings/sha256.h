// SHA-256 of a block of bytes, as a lower-case hex string. Used to tell whether an engine DLL is the reference
// build that tools/engines.manifest lists.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace edifon::app::settings_page {

std::string sha256Hex(const std::uint8_t* data, std::size_t size);

}  // namespace edifon::app::settings_page
