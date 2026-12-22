// Voice library files: hand-made files of every kind, every file of the reference set read and written back,
// and damaged files.
#include "doctest.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

#include "core/smaf/voice_msg.h"
#include "core/voicefile/m7p.h"
#include "core/voicefile/stream_list.h"
#include "core/voicefile/vma.h"
#include "core/voicefile/voice_file.h"
#include "core/voicefile/voice_list.h"
#include "voice_test_util.h"

using namespace edifon::core;
using namespace edifon::core::voicefile;
using voicetest::Bytes;
using voicetest::bytes;

namespace {

std::uint32_t be32(const Bytes& b, std::size_t at) {
    return ((std::uint32_t)b[at] << 24) | ((std::uint32_t)b[at + 1] << 16) | ((std::uint32_t)b[at + 2] << 8) | b[at + 3];
}

// Reads a file of any voice type and writes it back.
bool readAndWrite(const Bytes& data, FileType type, Findings* f, Bytes* out) {
    const ByteSpan s(data);
    switch (type) {
        case FileType::VmaFm: *out = writeVmaFm(readVmaFm(s, f)); return true;
        case FileType::VmaAdpcm: *out = writeVmaAdpcm(readVmaAdpcm(s, f)); return true;
        case FileType::Vm3:
        case FileType::Vm5: *out = writeVoiceList(readVoiceList(s, f), f); return true;
        case FileType::Sm3:
        case FileType::Sm5: *out = writeStreamWaveList(readStreamWaveList(s, f)); return true;
        case FileType::M7p: *out = writeM7p(readM7p(s, f)); return true;
        case FileType::Unknown: break;
    }
    return false;
}

}  // namespace

TEST_CASE("vma: an FM bank by hand") {
    VmaFmBank bank;
    for (int i = 0; i < 3; i++) {
        VmaFmVoice v;
        v.voice = makeVoice(Chip::MA2, VoiceKind::Fm, i == 2 ? 4 : 2);
        v.voice.fm.storedOperators = 4;
        v.voice.name = i == 0 ? "Piano" : i == 1 ? "A name longer than sixteen" : "";
        v.voice.place.bankMsb = 1;
        v.voice.place.program = (std::uint8_t)i;
        v.lead = (std::uint8_t)(i == 1 ? 5 : 0);
        v.voice.fm.drumKey = (std::uint8_t)(i == 1 ? 0x3C : 0);
        bank.voices.push_back(v);
    }
    const Bytes out = writeVmaFm(bank);
    REQUIRE(out.size() == 8 + 3 * 42);
    CHECK(std::memcmp(out.data(), "FM  ", 4) == 0);
    CHECK(be32(out, 4) == 3 * 42);
    CHECK(std::memcmp(out.data() + 8, "Piano\0", 6) == 0);
    CHECK(std::memcmp(out.data() + 24, "A name longer th", 16) == 0);
    const std::size_t rec1 = 8 + 48 + 26;
    CHECK(out[rec1] == 5);
    CHECK(out[rec1 + 1] == 1);
    CHECK(out[rec1 + 2] == 1);
    CHECK(out[rec1 + 25] == 0x3C);
    Findings f;
    const VmaFmBank back = readVmaFm(ByteSpan(out), &f);
    CHECK(f.empty());
    REQUIRE(back.voices.size() == 3);
    CHECK(back.voices[0].voice == bank.voices[0].voice);
    CHECK(back.voices[1].voice.name == "A name longer th");
    CHECK(back.voices[2].voice.fm.alg == 5);
    CHECK(writeVmaFm(back) == out);

    // the size field counts what follows it, trailing bytes included
    VmaFmBank withTail = back;
    withTail.trailing = bytes({1, 2, 3});
    const Bytes tail = writeVmaFm(withTail);
    CHECK(be32(tail, 4) == 3 * 42 + 3);
    CHECK(writeVmaFm(readVmaFm(ByteSpan(tail))) == tail);

    // a voice the format cannot hold is left out
    VmaFmBank wrong = back;
    wrong.voices[1].voice = makeVoice(Chip::MA5, VoiceKind::Fm, 2);
    Findings wf;
    CHECK(writeVmaFm(wrong, &wf).size() == 8 + 2 * 42);
    CHECK(wf.has("voicefile.wrong_voice"));
}

TEST_CASE("vma: an ADPCM set by hand") {
    VmaAdpcmSet set;
    for (int i = 1; i <= 2; i++) {
        AdpcmWaveInfo info;
        info.id = (std::uint8_t)i;
        info.name = i == 1 ? "Erhu" : "Pipa";
        info.group = 3;
        info.index = (std::uint8_t)(i - 1);
        info.rate = 8000;
        set.infos.push_back(info);
        AdpcmWave w;
        w.id = (std::uint16_t)i;
        w.data.assign(10 + i, (std::uint8_t)i);
        set.waves.push_back(w);
    }
    const Bytes out = writeVmaAdpcm(set);
    CHECK(std::memcmp(out.data(), "ADP ", 4) == 0);
    CHECK(be32(out, 4) == out.size() - 8);
    CHECK(std::memcmp(out.data() + 8, "FMT ", 4) == 0);
    CHECK(be32(out, 12) == 48);
    CHECK(out[16 + 1] == 1);
    CHECK(std::memcmp(out.data() + 16 + 2, "Erhu", 4) == 0);
    CHECK(out[16 + 22] == 0x1F);
    CHECK(out[16 + 23] == 0x40);
    CHECK(out[64] == 'W');
    CHECK(out[65] == 'A');
    CHECK(out[67] == 1);
    CHECK(be32(out, 68) == 11);
    Findings f;
    const VmaAdpcmSet back = readVmaAdpcm(ByteSpan(out), &f);
    CHECK(f.empty());
    REQUIRE(back.infos.size() == 2);
    CHECK(back.infos[1].name == "Pipa");
    REQUIRE(back.waves.size() == 2);
    CHECK(back.waves[1].data.size() == 12);
    CHECK(writeVmaAdpcm(back) == out);
}

TEST_CASE("vm3 and vm5: records, waves and user waveforms by hand") {
    VoiceList list;
    list.format = ListFormat::Vm3;
    ListVoice a;
    a.serial = 493;
    a.voice = makeVoice(Chip::MA3, VoiceKind::Fm, 2);
    a.voice.fm.storedOperators = 4;  // library records always have four
    a.voice.name = "GrandPno";
    ListVoice b;
    b.serial = 494;
    b.voice = makeDrumVoice(Chip::MA3, VoiceKind::Wave, 38);
    b.voice.wave.rom = false;
    b.voice.wave.waveId = 7;
    b.voice.name = "Snare";
    list.voices = {a, b};
    ListChunk waves;
    std::memcpy(waves.tag, "WVM3", 4);
    waves.kind = ListChunk::Kind::Waves;
    ListWave w;
    w.id = 7;
    w.header.assign(17, 0);
    w.header[0] = 3;
    w.samples.assign(100, 0x55);
    waves.waves.push_back(w);
    ListChunk user;
    std::memcpy(user.tag, "FWM3", 4);
    user.kind = ListChunk::Kind::UserWaveforms;
    ListUserWaveform u;
    u.ws = 23;
    u.data.assign(2048, 0x12);
    user.userWaveforms.push_back(u);
    list.chunks = {waves, user};

    const Bytes out = writeVoiceList(list);
    CHECK(std::memcmp(out.data(), "FMM3", 4) == 0);
    CHECK(be32(out, 4) == (24 + 31) + (24 + 16));
    CHECK(out[8] == 0x01);  // serial 493
    CHECK(out[9] == 0xED);
    CHECK(out[10] == 0x34);  // the length byte of an FM record
    CHECK(out[11] == 0x7C);
    CHECK(out[15] == 0);     // type FM
    CHECK(std::memcmp(out.data() + 16, "GrandPno", 8) == 0);
    CHECK(out[8 + 55 + 2] == 0x25);  // WT record
    CHECK(out[8 + 55 + 3] == 0x7D);
    CHECK(out[8 + 55 + 6] == 38);
    CHECK(out[8 + 55 + 7] == 1);
    const std::size_t chunk = 8 + 95;
    CHECK(std::memcmp(out.data() + chunk, "WVM3", 4) == 0);
    CHECK(be32(out, chunk + 4) == 3 + 117);
    CHECK(out[chunk + 8] == 7);
    CHECK(out[chunk + 9] == 0);
    CHECK(out[chunk + 10] == 117);
    CHECK(out[chunk + 11] == 3);  // the flags byte opens the 17-byte header

    Findings f;
    const VoiceList back = readVoiceList(ByteSpan(out), &f);
    CHECK(f.empty());
    REQUIRE(back.voices.size() == 2);
    CHECK(back.voices[0].voice == a.voice);
    CHECK(back.voices[1].voice == b.voice);
    CHECK(back.voices[0].serial == 493);
    REQUIRE(back.findWave(7) != nullptr);
    CHECK(back.findWave(7)->flags() == 3);
    CHECK(back.findWave(7)->samples.size() == 100);
    REQUIRE(back.chunks.size() == 2);
    REQUIRE(back.chunks[1].userWaveforms.size() == 1);
    CHECK(back.chunks[1].userWaveforms[0].ws == 23);
    CHECK(writeVoiceList(back) == out);

    // vm5: the four kinds, an empty wave and an HV chunk kept as bytes
    VoiceList l5;
    l5.format = ListFormat::Vm5;
    const VoiceKind kinds[] = {VoiceKind::Fm, VoiceKind::Wave, VoiceKind::AlFm, VoiceKind::AlWave};
    const std::uint8_t lengths[] = {0x24, 0x15, 0x3F, 0x30};
    for (int i = 0; i < 4; i++) {
        ListVoice v;
        v.serial = (std::uint16_t)i;
        v.voice = makeVoice(Chip::MA5, kinds[i], 4);
        v.voice.name = "V" + std::to_string(i);
        l5.voices.push_back(v);
    }
    ListChunk w5;
    std::memcpy(w5.tag, "WVM5", 4);
    w5.kind = ListChunk::Kind::Waves;
    ListWave e;
    e.zeroSize = true;
    e.header = {0};
    w5.waves.push_back(e);
    ListWave full;
    full.id = 1;
    full.name = "Kick";
    full.header = {0};
    full.samples.assign(40, 0x88);
    w5.waves.push_back(full);
    ListChunk hv;
    std::memcpy(hv.tag, "HVM5", 4);
    hv.raw = bytes({1, 2, 3, 4, 5});
    l5.chunks = {w5, hv};
    const Bytes o5 = writeVoiceList(l5);
    std::size_t at = 8;
    for (int i = 0; i < 4; i++) {
        CHECK(o5[at + 18] == lengths[i]);
        CHECK(o5[at + 23] == i);
        CHECK(o5[at + 2] == 'V');
        at += 19 + o5[at + 18];
    }
    CHECK(std::memcmp(o5.data() + at, "WVM5", 4) == 0);
    CHECK(be32(o5, at + 4) == 20 + 19 + 41);
    CHECK(o5[at + 8 + 17] == 0);  // the empty wave: size 0, flags byte present
    CHECK(o5[at + 8 + 18] == 0);
    Findings f5;
    const VoiceList b5 = readVoiceList(ByteSpan(o5), &f5);
    CHECK(f5.empty());
    REQUIRE(b5.voices.size() == 4);
    for (int i = 0; i < 4; i++) CHECK(b5.voices[i].voice == l5.voices[i].voice);
    REQUIRE(b5.chunks.size() == 2);
    REQUIRE(b5.chunks[0].waves.size() == 2);
    CHECK(b5.chunks[0].waves[0].zeroSize);
    CHECK(b5.chunks[0].waves[1].name == "Kick");
    CHECK(b5.chunks[1].raw == hv.raw);
    CHECK(writeVoiceList(b5) == o5);

    // an AL voice cannot go into a .vm3, an MA-5 voice not into a .vm3 at all
    VoiceList mixed = list;
    mixed.voices.push_back(l5.voices[2]);
    Findings mf;
    CHECK(writeVoiceList(mixed, &mf) == out);
    CHECK(mf.has("voicefile.wrong_voice"));
}

TEST_CASE("sm3 and sm5: stream wave lists by hand") {
    for (StreamListFormat format : {StreamListFormat::Sm3, StreamListFormat::Sm5}) {
        StreamWaveList list;
        list.format = format;
        for (int i = 1; i <= 3; i++) {
            StreamWave w;
            w.id = (std::uint8_t)i;
            w.name = "wave" + std::to_string(i) + ".wav";
            w.format = format == StreamListFormat::Sm3 ? 0x10 : 0xA0;
            w.rate = 16000;
            w.samples.assign(5 * i, (std::uint8_t)i);
            list.waves.push_back(w);
        }
        const Bytes out = writeStreamWaveList(list);
        const bool sm3 = format == StreamListFormat::Sm3;
        CHECK(std::memcmp(out.data(), sm3 ? "SPM3" : "SPM5", 4) == 0);
        CHECK(be32(out, 4) == out.size() - 8);
        CHECK(out[8] == 1);
        CHECK(be32(out, sm3 ? 9 : 25) == 5);
        CHECK(out[sm3 ? 13 : 29] == (sm3 ? 0x10 : 0xA0));
        CHECK(out[sm3 ? 14 : 30] == 0x3E);
        Findings f;
        const StreamWaveList back = readStreamWaveList(ByteSpan(out), &f);
        CHECK(f.empty());
        REQUIRE(back.waves.size() == 3);
        CHECK(back.waves[2].samples.size() == 15);
        if (!sm3) CHECK(back.waves[1].name == "wave2.wav");
        CHECK(writeStreamWaveList(back) == out);
    }
}

TEST_CASE("m7p: the record tree by hand") {
    M7pFile file;
    file.hasRoot = true;
    file.root.tag = 0;
    file.root.form = M7pNode::Form::List;
    M7pNode voice;
    voice.tag = 0x898;
    voice.form = M7pNode::Form::Container;
    M7pNode name;
    name.tag = 0xC8;
    name.data = {'P', 'i', 'a', 'n', 'o', 0, 'T', 'u', 'n', 'e', 0};
    M7pNode headerBox;
    headerBox.tag = 0x3E8;
    headerBox.form = M7pNode::Form::Container;
    M7pNode header;
    header.tag = 0x4B0;
    header.data.assign(24, 0);
    header.data[3] = 0x7C;
    header.data[4] = 2;
    header.data[5] = 5;
    headerBox.children.push_back(header);
    M7pNode fm;
    fm.tag = 0x578;
    fm.data.assign(59, 0x11);
    voice.children = {name, headerBox, fm};
    file.root.children = {voice};
    const Bytes out = writeM7p(file);
    CHECK(be32(out, 0) == 0);
    CHECK(be32(out, 4) == out.size() - 8);
    CHECK(be32(out, 8) == 1);  // the root's count
    CHECK(be32(out, 12) == 0x898);
    CHECK(be32(out, 20) == 0);  // a container holds one list record
    CHECK(be32(out, 24) == be32(out, 16) - 8);
    CHECK(be32(out, 28) == 3);
    CHECK(detectFileType(ByteSpan(out)) == FileType::M7p);
    Findings f;
    const M7pFile back = readM7p(ByteSpan(out), &f);
    CHECK(f.empty());
    CHECK(writeM7p(back) == out);
    const std::vector<M7pVoice> voices = m7pVoices(back);
    REQUIRE(voices.size() == 1);
    CHECK(voices[0].voice.name == "Piano");
    CHECK(voices[0].category == "Tune");
    CHECK(voices[0].voice.place.program == 5);
    CHECK(voices[0].voice.place.bankLsb == 2);
    CHECK(voices[0].fmBlock.size() == 59);
    CHECK(voices[0].voice.kind == VoiceKind::Fm);  // record 578 with ALG 1 and no filter: a 2-operator voice
    CHECK(voices[0].zones.size() == 1);
}

// The reference set has about 1400 voice files (32 MB, 330,000 voices); reading all of them takes most of a minute in
// a debug build. By default the test takes an even sample of each extension (the .m7p files are 2.5 MB trees, so
// only two of them); EDIFON_VOICE_CORPUS=full takes all.
TEST_CASE("corpus: every voice file reads without errors and writes back identical") {
    std::vector<std::string> files;
    const char* env = std::getenv("EDIFON_VOICE_CORPUS");
    const bool full = env != nullptr && std::string(env) == "full";
    const std::vector<std::string> found = voicetest::referenceFiles({".vma", ".vm3", ".vm5", ".sm3", ".sm5", ".m7p"});
    for (const char* ext : {".vma", ".vm3", ".vm5", ".sm3", ".sm5", ".m7p"}) {
        std::vector<std::string> all;
        for (const std::string& f : found)
            if (voicetest::hasExtension(f, {ext})) all.push_back(f);
        const std::size_t want = full ? all.size() : std::string(ext) == ".m7p" ? 2 : 16;
        const std::size_t step = all.size() > want ? all.size() / want : 1;
        for (std::size_t i = 0; i < all.size() && i / step < want; i += step) files.push_back(all[i]);
    }
    if (files.empty()) {
        MESSAGE("no reference voice files found; test skipped");
        return;
    }
    const auto started = std::chrono::steady_clock::now();
    std::map<FileType, int> counts;
    std::size_t voices = 0, raw = 0;
    for (const std::string& path : files) {
        Bytes data;
        REQUIRE_MESSAGE(voicetest::readAll(path, &data), path);
        const FileType type = detectFileType(ByteSpan(data));
        CHECK_MESSAGE(type != FileType::Unknown, path);
        if (type == FileType::Unknown) continue;
        counts[type]++;
        Findings f;
        Bytes out;
        if (type == FileType::Vm3 || type == FileType::Vm5) {
            const VoiceList list = readVoiceList(ByteSpan(data), &f);
            voices += list.voices.size();
            for (const ListVoice& lv : list.voices) raw += lv.voice.kind == VoiceKind::Raw;
            out = writeVoiceList(list, &f);
        } else {
            REQUIRE(readAndWrite(data, type, &f, &out));
        }
        for (const Finding& fi : f.all())
            if (fi.severity == Severity::Error) FAIL_CHECK(path << ": " << fi.code << ": " << fi.detail);
        CHECK_MESSAGE(out == data, path);
    }
    CHECK(raw == 0);  // every library voice has a known layout
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    const std::string which = full ? "all voice files: " : "a sample of the voice files: ";
    MESSAGE(which << files.size() << " (vma FM " << counts[FileType::VmaFm] << ", vma ADPCM " << counts[FileType::VmaAdpcm]
                            << ", vm3 " << counts[FileType::Vm3] << ", vm5 " << counts[FileType::Vm5] << ", sm3 " << counts[FileType::Sm3]
                            << ", sm5 " << counts[FileType::Sm5] << ", m7p " << counts[FileType::M7p] << "), " << voices << " voices, " << ms
                            << " ms");
}

TEST_CASE("m7p: the default voice sets list their voices") {
    const std::vector<std::string> files = voicetest::referenceFiles({"default.m7p"});
    if (files.empty()) {
        MESSAGE("no default.m7p found; test skipped");
        return;
    }
    Bytes data;
    REQUIRE(voicetest::readAll(files[0], &data));
    const M7pFile file = readM7p(ByteSpan(data));
    const std::vector<M7pVoice> voices = m7pVoices(file);
    REQUIRE(voices.size() >= 128);
    CHECK(voices[0].voice.name == "GrandPno");
    CHECK(voices[1].voice.name == "BritePno");
    CHECK(voices[1].voice.place.program == 1);
    CHECK(voices[0].fmBlock.size() == 59);
    // 20 banks of 128: 124/0..9, then drum kits 0..9 of bank 125/0 with one voice per key
    REQUIRE(voices.size() == 2560);
    CHECK(voices[128 * 3 + 5].voice.place.bankMsb == 0x7C);
    CHECK(voices[128 * 3 + 5].voice.place.bankLsb == 3);
    CHECK(voices[128 * 3 + 5].voice.place.program == 5);
    CHECK(voices[128 * 12 + 36].voice.place.bankMsb == 0x7D);
    CHECK(voices[128 * 12 + 36].voice.place.program == 2);
    CHECK(voices[128 * 12 + 36].voice.place.key == 36);
}

// Every AL voice of Yamaha's AL library decodes into values inside the parameter table's ranges.
TEST_CASE("vm5: the AL voices of VLA-MA5 lie inside the parameter ranges") {
    std::size_t al = 0, outside = 0;
    for (const std::string& path : voicetest::referenceFiles({".vm5"})) {
        if (path.find("VLA-MA5") == std::string::npos) continue;
        Bytes data;
        REQUIRE(voicetest::readAll(path, &data));
        for (const ListVoice& lv : readVoiceList(ByteSpan(data)).voices) {
            const Voice& v = lv.voice;
            if (v.kind != VoiceKind::AlFm && v.kind != VoiceKind::AlWave) continue;
            al++;
            for (const VoiceParamInfo& p : voiceParams(Chip::MA5, v.kind)) {
                const int ops = p.group == ParamGroup::Operator ? operatorCount(v) : 1;
                for (int k = 0; k < ops; k++) {
                    const int value = voiceParam(v, p.id, k);
                    if (value < p.minimum || value > p.maximum) {
                        outside++;
                        if (outside < 10) MESSAGE(path << ": " << v.name << ": " << std::string(p.key) << " = " << value);
                    }
                }
            }
        }
    }
    if (al == 0) MESSAGE("no VLA-MA5 files found; test skipped");
    else MESSAGE("VLA-MA5: " << al << " AL voices");
    CHECK(outside == 0);
}

// Every voice of every .m7p turns into message-21 voices whose values lie in the ranges of the parameter table, and
// that encode and decode to themselves.
TEST_CASE("m7p: every project voice becomes MA-7 voices inside the parameter ranges") {
    const std::vector<std::string> files = voicetest::referenceFiles({".m7p"});
    if (files.empty()) {
        MESSAGE("no .m7p found; test skipped");
        return;
    }
    std::size_t voiceCount = 0, zoneCount = 0, outside = 0;
    std::set<std::string> noZones;
    for (std::size_t fi = 0; fi < files.size() && fi < 4; fi++) {  // the files repeat the same default set
        Bytes data;
        REQUIRE(voicetest::readAll(files[fi], &data));
        for (const M7pVoice& mv : m7pVoices(readM7p(ByteSpan(data)))) {
            voiceCount++;
            // a wave voice with no used zone (no ROM wave and no wave number: the "Noise" presets Seashore,
            // Helicptr, Applause of the MA-7 voice map) has no message-21 form that the files show
            if (mv.zones.empty()) {
                CHECK_MESSAGE((mv.header.size() > 7 && mv.header[7] == 1), files[fi] << ": " << mv.voice.name);
                noZones.insert(mv.voice.name);
                continue;
            }
            for (const Voice& z : mv.zones) {
                zoneCount++;
                REQUIRE(z.kind != VoiceKind::Raw);
                for (const VoiceParamInfo& p : voiceParams(Chip::MA7, z.kind)) {
                    if ((p.group == ParamGroup::Filter && !z.hasFilter) || (p.group == ParamGroup::PitchEg && !z.hasPitchEg)) continue;
                    const int ops = p.group == ParamGroup::Operator ? operatorCount(z) : 1;
                    for (int k = 0; k < ops; k++) {
                        const int value = voiceParam(z, p.id, k);
                        if (value < p.minimum || value > p.maximum) {
                            outside++;
                            MESSAGE(files[fi] << ": " << mv.voice.name << ": " << std::string(p.key) << " = " << value);
                        }
                    }
                }
                const Bytes m = smaf::encodeVoiceMessage(z);
                Voice back;
                REQUIRE(smaf::decodeVoiceMessage(ByteSpan(m), &back));
                back.name = z.name;
                CHECK(back == z);
            }
        }
    }
    CHECK(outside == 0);
    std::string names;
    for (const std::string& n : noZones) names += " " + n;
    MESSAGE(".m7p: " << voiceCount << " voices, " << zoneCount << " message-21 voices; wave voices without a zone:" << names);
    CHECK(noZones.size() <= 3);
}

TEST_CASE("damage: voice files that are cut, flipped and shuffled never crash") {
    std::vector<Bytes> bases;
    // hand-made ones
    {
        VoiceList l;
        l.format = ListFormat::Vm5;
        ListVoice v;
        v.voice = makeVoice(Chip::MA5, VoiceKind::AlFm, 4);
        l.voices = {v, v};
        ListChunk c;
        std::memcpy(c.tag, "WVM5", 4);
        c.kind = ListChunk::Kind::Waves;
        ListWave w;
        w.header = {0};
        w.samples.assign(30, 1);
        c.waves = {w, w};
        l.chunks = {c};
        bases.push_back(writeVoiceList(l));
        l.format = ListFormat::Vm3;
        l.voices[0].voice = makeVoice(Chip::MA3, VoiceKind::Fm, 4);
        l.voices[1].voice = makeVoice(Chip::MA3, VoiceKind::Wave);
        std::memcpy(l.chunks[0].tag, "WVM3", 4);
        bases.push_back(writeVoiceList(l));
    }
    // small real files of each type
    std::map<FileType, int> taken;
    for (const std::string& path : voicetest::referenceFiles({".vma", ".vm3", ".vm5", ".sm3", ".sm5", ".m7p"})) {
        Bytes data;
        if (!voicetest::readAll(path, &data) || data.size() > 16000) continue;
        const FileType t = detectFileType(ByteSpan(data));
        if (taken[t] >= 2) continue;
        taken[t]++;
        bases.push_back(data);
    }
    MESSAGE("damage test on " << bases.size() << " base files");
    voicetest::Rng rng{0x13579BDFu};
    const auto started = std::chrono::steady_clock::now();
    for (int iter = 0; iter < 2000; iter++) {
        Bytes data = bases[rng.below(bases.size())];
        const Bytes signature(data.begin(), data.begin() + (data.size() < 4 ? data.size() : 4));
        voicetest::damage(data, rng);
        // keep the signature most of the time, so that the readers get past it
        if ((rng.next() & 3) != 0 && data.size() >= 4 && signature.size() == 4) std::memcpy(data.data(), signature.data(), 4);
        const FileType types[] = {FileType::VmaFm, FileType::VmaAdpcm, FileType::Vm3, FileType::Sm3, FileType::M7p};
        for (FileType t : types) {
            Findings f;
            Bytes once;
            readAndWrite(data, t, &f, &once);
            REQUIRE(f.all().size() < 100000);
            if (t == FileType::M7p)
                for (const M7pVoice& mv : m7pVoices(readM7p(ByteSpan(data))))
                    for (const Voice& z : mv.zones) CHECK(!smaf::encodeVoiceMessage(z).empty());
            // what was read is writable, and reading that gives the same again
            if (detectFileType(ByteSpan(data)) == t || (t == FileType::Vm3 && detectFileType(ByteSpan(data)) == FileType::Vm5) ||
                (t == FileType::Sm3 && detectFileType(ByteSpan(data)) == FileType::Sm5)) {
                Bytes twice;
                readAndWrite(once, t, nullptr, &twice);
                CHECK(twice == once);
            }
        }
    }
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count();
    MESSAGE("damage test: " << seconds << " s");
    CHECK(seconds < 60);
}

TEST_CASE("m7p: a file of more voices than are listed gives the first ones only") {
    voicefile::M7pFile file;
    file.hasRoot = true;
    file.root.form = voicefile::M7pNode::Form::List;
    for (std::size_t i = 0; i < voicefile::kMaxM7pVoices + 100; i++) {
        voicefile::M7pNode v;
        v.tag = 0x898;
        v.form = voicefile::M7pNode::Form::List;
        file.root.children.push_back(v);
    }
    CHECK(voicefile::m7pVoices(file).size() == voicefile::kMaxM7pVoices);
}
