// SHA-256, to check that an engine folder holds exactly the DLL builds Edifon was measured against.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace edifon::engine {

class Sha256 {
public:
    Sha256();
    void update(const void* data, std::size_t size);
    // The digest as 64 lower-case hex digits. The object is spent afterwards.
    std::string hex();

private:
    void block(const std::uint8_t* p);
    std::uint32_t h_[8];
    std::uint8_t buffer_[64];
    std::size_t used_ = 0;
    std::uint64_t length_ = 0;
};

std::string sha256Hex(const void* data, std::size_t size);

}  // namespace edifon::engine
