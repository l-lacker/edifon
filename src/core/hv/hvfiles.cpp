#include "core/hv/hvfiles.h"

#include <cstring>

#include "core/hv/mthv.h"
#include "core/text/sjis.h"

namespace edifon::core::hv {

namespace {

bool magic(ByteSpan b, const char* m, Findings* f) {
    if (b.size < 8 || std::memcmp(b.data, m, 4) != 0) {
        f->error("hv.file.magic", std::string("not a file starting with ") + (m[3] == 0 ? "HVP" : m));
        return false;
    }
    ByteReader r(b.sub(4, 4));
    if ((std::uint64_t)r.u32be() + 8 != b.size) f->note("hv.file.size", "the size field does not match the file");
    return true;
}

void header(ByteWriter& w, const char* m, std::size_t bodySize) {
    w.bytes(m, 4);
    w.u32be((std::uint32_t)bodySize);
}

}  // namespace

std::string nameText(const std::vector<std::uint8_t>& name) {
    std::size_t n = 0;
    while (n < name.size() && name[n] != 0) n++;
    return text::sjisToUtf8(ByteSpan(name.data(), n));
}

ScriptSet readHs5(ByteSpan b, Findings* f) {
    ScriptSet set;
    if (!magic(b, "HSM5", f)) return set;
    std::size_t pos = 8;
    while (pos + 21 <= b.size) {
        NamedScript s;
        s.number = b[pos];
        s.name = b.sub(pos + 1, 16).copy();
        ByteReader r(b.sub(pos + 17, 4));
        const std::uint32_t n = r.u32be();
        if (n > b.size - pos - 21) break;
        s.script = scriptFromBytes(s.number, b.sub(pos + 21, n));
        set.scripts.push_back(s);
        pos += 21 + n;
    }
    if (pos < b.size) {
        f->warn("hv.file.truncated", std::to_string(b.size - pos) + " bytes after the last whole script");
        set.trailing = b.sub(pos, b.size - pos).copy();
    }
    return set;
}

std::vector<std::uint8_t> writeHs5(const ScriptSet& set, Findings* findings) {
    ByteWriter body;
    bool cut = false, lossy = false;
    for (const NamedScript& s : set.scripts) {
        body.u8((std::uint32_t)s.number);
        std::vector<std::uint8_t> name = s.name;
        cut = cut || s.name.size() > 16;
        name.resize(16, 0);
        body.bytes(name.data(), 16);
        bool lossless = true;
        const std::vector<std::uint8_t> bytes = scriptToBytes(s.script, &lossless);
        lossy = lossy || !lossless;
        body.u32be((std::uint32_t)bytes.size());
        body.bytes(bytes.data(), bytes.size());
    }
    if (cut && findings != nullptr) findings->warn("hv.write.field_cut", "a script name is longer than the 16 bytes of its field; it was cut");
    if (lossy && findings != nullptr) findings->warn("hv.write.text_lossy", "a script has characters its code page cannot write; they were replaced");
    body.bytes(set.trailing.data(), set.trailing.size());
    ByteWriter w;
    header(w, "HSM5", body.size());
    w.bytes(body.buffer().data(), body.size());
    return w.buffer();
}

HvVoiceFile readHv5(ByteSpan b, Findings* f) {
    HvVoiceFile file;
    file.library = true;
    if (!magic(b, "HVM5", f)) return file;
    std::size_t pos = 8;
    for (; pos + 64 <= b.size; pos += 64) {
        HvVoice v;
        v.number = b[pos];
        v.name = b.sub(pos + 1, 16).copy();
        v.params = b.sub(pos + 17, 47).copy();
        file.voices.push_back(v);
    }
    if (pos < b.size) {
        f->warn("hv.file.truncated", std::to_string(b.size - pos) + " bytes after the last whole voice");
        file.trailing = b.sub(pos, b.size - pos).copy();
    }
    return file;
}

HvVoiceFile readHvp(ByteSpan b, Findings* f) {
    HvVoiceFile file;
    if (!magic(b, "HVP\0", f)) return file;
    std::size_t pos = 8;
    ByteSpan hvd, hvn;
    ByteWriter other;
    while (pos + 8 <= b.size) {
        ByteReader r(b.sub(pos + 4, 4));
        const std::uint32_t n = r.u32be();
        if (n > b.size - pos - 8) break;
        const ByteSpan body = b.sub(pos + 8, n);
        if (std::memcmp(b.data + pos, "HVD\0", 4) == 0 && hvd.data == nullptr) hvd = body;
        else if (std::memcmp(b.data + pos, "HVN\0", 4) == 0 && hvn.data == nullptr) hvn = body;
        else other.bytes(b.sub(pos, 8 + n));
        pos += 8 + n;
    }
    other.bytes(b.sub(pos, b.size - pos));
    if (pos < b.size) f->warn("hv.file.truncated", std::to_string(b.size - pos) + " bytes do not form a chunk");
    // A file whose parts do not fit the record sizes is kept whole as trailing bytes, so it is still written back.
    if (hvd.size % 48 != 0 || hvn.size % 17 != 0 || (hvn.size != 0 && hvd.size / 48 != hvn.size / 17) || hvd.data == nullptr) {
        file.trailing = b.sub(8, b.size - 8).copy();
        return file;
    }
    for (std::size_t i = 0; i < hvd.size / 48; i++) {
        HvVoice v;
        v.number = hvd[i * 48];
        v.params = hvd.sub(i * 48 + 1, 47).copy();
        if (hvn.size != 0) v.name = hvn.sub(i * 17 + 1, 16).copy();
        file.voices.push_back(v);
    }
    file.trailing = other.buffer();
    return file;
}

std::vector<std::uint8_t> writeHvVoiceFile(const HvVoiceFile& file, Findings* findings) {
    ByteWriter body;
    bool cut = false;
    if (file.library) {
        for (const HvVoice& v : file.voices) {
            body.u8((std::uint32_t)v.number);
            std::vector<std::uint8_t> name = v.name, params = v.params;
            cut = cut || v.name.size() > 16 || v.params.size() > 47;
            name.resize(16, 0);
            params.resize(47, 0);
            body.bytes(name.data(), 16);
            body.bytes(params.data(), 47);
        }
        body.bytes(file.trailing.data(), file.trailing.size());
    } else if (file.voices.empty()) {
        body.bytes(file.trailing.data(), file.trailing.size());
    } else {
        ByteWriter hvd, hvn;
        bool names = false;
        for (const HvVoice& v : file.voices) {
            std::vector<std::uint8_t> name = v.name, params = v.params;
            names = names || !v.name.empty();
            cut = cut || v.name.size() > 16 || v.params.size() > 47;
            name.resize(16, 0);
            params.resize(47, 0);
            hvd.u8((std::uint32_t)v.number);
            hvd.bytes(params.data(), 47);
            hvn.u8((std::uint32_t)v.number);
            hvn.bytes(name.data(), 16);
        }
        header(body, "HVD\0", hvd.size());
        body.bytes(hvd.buffer().data(), hvd.size());
        if (names) {
            header(body, "HVN\0", hvn.size());
            body.bytes(hvn.buffer().data(), hvn.size());
        }
        body.bytes(file.trailing.data(), file.trailing.size());
    }
    if (cut && findings != nullptr) findings->warn("hv.write.field_cut", "a voice name or its parameters are longer than their fields (16 and 47 bytes); they were cut");
    ByteWriter w;
    header(w, file.library ? "HVM5" : "HVP\0", body.size());
    w.bytes(body.buffer().data(), body.size());
    return w.buffer();
}

}  // namespace edifon::core::hv
