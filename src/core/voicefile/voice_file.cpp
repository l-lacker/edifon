#include "core/voicefile/voice_file.h"

#include <cstring>

namespace edifon::core::voicefile {

FileType detectFileType(ByteSpan data) {
    if (data.size < 8) return FileType::Unknown;
    const char* s = (const char*)data.data;
    if (std::memcmp(s, "FM  ", 4) == 0) return FileType::VmaFm;
    if (std::memcmp(s, "ADP ", 4) == 0) return FileType::VmaAdpcm;
    if (std::memcmp(s, "FMM3", 4) == 0) return FileType::Vm3;
    if (std::memcmp(s, "VOM5", 4) == 0) return FileType::Vm5;
    if (std::memcmp(s, "SPM3", 4) == 0) return FileType::Sm3;
    if (std::memcmp(s, "SPM5", 4) == 0) return FileType::Sm5;
    ByteReader r(data);
    const std::uint32_t tag = r.u32be();
    const std::uint32_t len = r.u32be();
    if (tag == 0 && len == data.size - 8 && len >= 4) return FileType::M7p;
    return FileType::Unknown;
}

const char* fileTypeName(FileType type) {
    switch (type) {
        case FileType::VmaFm: return "MA-2 FM voice bank (.vma)";
        case FileType::VmaAdpcm: return "MA-2 ADPCM voice set (.vma)";
        case FileType::Vm3: return "MA-3 voice list (.vm3)";
        case FileType::Vm5: return "MA-5 voice list (.vm5)";
        case FileType::Sm3: return "MA-3 stream wave list (.sm3)";
        case FileType::Sm5: return "MA-5 stream wave list (.sm5)";
        case FileType::M7p: return "MA-7 project or voice set (.m7p)";
        case FileType::Unknown: break;
    }
    return "unknown";
}

std::string nameFromField(ByteSpan field) {
    std::string s;
    for (std::size_t i = 0; i < field.size && i < 16; i++) {
        const std::uint8_t c = field[i];
        if (c == 0) break;
        s += (c >= 0x20 && c < 0x7F) ? (char)c : '?';
    }
    return s;
}

void writeNameField(ByteWriter& out, const std::string& name, const std::uint8_t* original, Findings* findings) {
    if (original != nullptr && nameFromField(ByteSpan(original, 16)) == name) {
        out.bytes(original, 16);
        return;
    }
    bool cut = name.size() > 16;
    for (std::size_t i = 0; i < 16; i++) {
        if (i >= name.size()) {
            out.u8(0);
            continue;
        }
        const std::uint8_t c = (std::uint8_t)name[i];
        cut = cut || !(c >= 0x20 && c < 0x7F);
        out.u8((c >= 0x20 && c < 0x7F) ? c : '?');
    }
    if (cut && findings != nullptr)
        findings->warn("voicefile.write.name_cut", "the name \"" + name + "\" does not fit the field (16 ASCII characters); it was cut or its other characters became \"?\"");
}

}  // namespace edifon::core::voicefile
