// The browser's Voices section without any interface: kinds of voice, the tree of source, library file and voice,
// opening, searching (src/app/windows/browser/browser_voices.h).
#include <map>

#include "doctest.h"

#include "app/files.h"
#include "app/windows/browser/browser_voices.h"
#include "core/model/edit.h"
#include "core/voicefile/voice_list.h"
#include "core/voicelib.h"

using namespace edifon;
using namespace edifon::app::browser;

namespace {

struct MemoryFs {
    std::map<std::string, std::vector<std::uint8_t>> files;
    core::LibraryFs fs() {
        core::LibraryFs f;
        f.list = [this](const std::string& folder, std::vector<core::LibraryEntry>* out) {
            std::map<std::string, core::LibraryEntry> seen;
            const std::string prefix = folder + "/";
            for (const auto& kv : files) {
                if (kv.first.compare(0, prefix.size(), prefix) != 0) continue;
                const std::string rest = kv.first.substr(prefix.size());
                const std::size_t slash = rest.find('/');
                core::LibraryEntry e;
                e.name = rest.substr(0, slash);
                e.isDir = slash != std::string::npos;
                e.size = e.isDir ? 0 : kv.second.size();
                seen[e.name] = e;
            }
            if (seen.empty()) return false;
            out->clear();
            for (const auto& kv : seen) out->push_back(kv.second);
            return true;
        };
        f.read = [this](const std::string& path, std::vector<std::uint8_t>* out, std::uint64_t maxBytes) {
            const auto it = files.find(path);
            if (it == files.end() || it->second.size() > maxBytes) return false;
            *out = it->second;
            return true;
        };
        return f;
    }
};

core::Voice named(core::Voice v, const char* name) {
    v.name = name;
    return v;
}

std::vector<std::uint8_t> vm3() {
    core::voicefile::VoiceList l;
    l.format = core::voicefile::ListFormat::Vm3;
    core::voicefile::ListVoice a, b, c;
    a.voice = named(core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 4), "Bell");
    b.voice = named(core::makeDrumVoice(core::Chip::MA3, core::VoiceKind::Wave, 36), "Kick");
    c.voice = named(core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 2), "Bright Bell");
    l.voices = {a, b, c};
    return core::voicefile::writeVoiceList(l);
}

}  // namespace

TEST_CASE("browser voices: the kind of a voice, whether it can be heard, and the key") {
    core::CatalogueVoice fm2, fm4, wave, drum;
    fm2.kind = core::VoiceKind::Fm;
    fm2.operators = 2;
    fm4.kind = core::VoiceKind::Fm;
    fm4.operators = 4;
    wave.kind = core::VoiceKind::Wave;
    drum.kind = core::VoiceKind::Wave;
    drum.drum = true;
    drum.place.key = 38;
    CHECK(kindLabel(fm2) == VoiceKindLabel::Fm2);
    CHECK(kindLabel(fm4) == VoiceKindLabel::Fm4);
    CHECK(kindLabel(wave) == VoiceKindLabel::Wave);
    CHECK(kindLabel(drum) == VoiceKindLabel::Drum);
    CHECK(std::string(kindEnglish(VoiceKindLabel::Fm4)) == "FM 4");
    CHECK(canHear(fm2));
    CHECK(canHear(fm4));
    CHECK(canHear(wave));
    CHECK(canHear(drum));
    core::CatalogueVoice raw;
    raw.kind = core::VoiceKind::Raw;
    CHECK_FALSE(canHear(raw));  // its layout is not known
    CHECK(hearKey(fm2) == 60);
    CHECK(hearKey(drum) == 38);
}

TEST_CASE("browser voices: the tree of libraries and voices, opening, searching") {
    MemoryFs m;
    m.files["root/Lib/a.vm3"] = vm3();
    m.files["root/Lib/b.vm3"] = vm3();
    core::VoiceCatalogue cat(m.fs());
    cat.scan("root");
    REQUIRE(cat.files().size() == 2);
    std::vector<SourceView> sources(1);
    sources[0].title = "Voices folder";
    sources[0].catalogue = &cat;

    Shelf shelf;
    std::vector<ShelfRow> rows;
    // two files, closed: one row each, no caption for the only source
    shelf.rows(sources, "", &rows);
    REQUIRE(rows.size() == 2);
    CHECK(rows[0].type == ShelfRow::Type::File);
    CHECK(rows[0].depth == 0);
    CHECK(rows[0].name == "a.vm3");
    CHECK(rows[0].detail == "Lib");
    CHECK_FALSE(rows[0].open);

    // an open file that is not read yet says so and asks to be read
    shelf.toggleFile(0, 0);
    std::vector<std::pair<int, int>> want;
    shelf.rows(sources, "", &rows, &want);
    REQUIRE(rows.size() == 3);
    CHECK(rows[1].type == ShelfRow::Type::Note);
    REQUIRE(want.size() == 1);
    CHECK(want[0] == std::make_pair(0, 0));

    // read, its voices are listed with their kinds and the chip of the file
    REQUIRE(cat.load(0));
    want.clear();
    shelf.rows(sources, "", &rows, &want);
    CHECK(want.empty());
    REQUIRE(rows.size() == 5);
    CHECK(rows[1].type == ShelfRow::Type::Voice);
    CHECK(rows[1].depth == 1);
    CHECK(rows[1].name == "Bell");
    CHECK(rows[1].kind == VoiceKindLabel::Fm4);
    CHECK(rows[1].chip == core::Chip::MA3);
    CHECK(rows[2].kind == VoiceKindLabel::Drum);
    CHECK(rows[2].voice == 1);

    // a search opens what it finds and leaves out what it does not; files not read cannot match
    shelf.rows(sources, "bright", &rows);
    REQUIRE(rows.size() == 2);
    CHECK(rows[0].type == ShelfRow::Type::File);
    CHECK(rows[0].byFilter);
    CHECK(rows[1].name == "Bright Bell");
    shelf.rows(sources, "zzz", &rows);
    REQUIRE(rows.size() == 1);
    CHECK(rows[0].type == ShelfRow::Type::Note);

    // with more than one source each has its caption, and a closed source hides its files
    core::VoiceCatalogue second(m.fs());
    second.scan("root");
    sources.push_back(sources[0]);
    sources[1].title = "Mine";
    sources[1].catalogue = &second;
    shelf.rows(sources, "", &rows);
    CHECK(rows[0].type == ShelfRow::Type::Source);
    shelf.toggleSource(0);
    shelf.rows(sources, "", &rows);
    REQUIRE(rows.size() >= 2);
    CHECK(rows[0].type == ShelfRow::Type::Source);
    CHECK_FALSE(rows[0].open);
    CHECK(rows[1].type == ShelfRow::Type::Source);
}

TEST_CASE("files: ringtones of other makers are named, not 'unknown'") {
    const std::vector<std::uint8_t> melo = {'m', 'e', 'l', 'o', 0, 0};
    const std::vector<std::uint8_t> nothing = {1, 2, 3};
    CHECK(app::sniffFile(melo, "x.bin") == app::FileKind::Unknown);
    CHECK(app::foreignRingtoneName(melo, "x.bin") == "i-melody (DoCoMo)");
    CHECK(app::foreignRingtoneName(nothing, "tune.dxm") == "Feelsound (DDI Pocket)");
    CHECK(app::foreignRingtoneName(nothing, "tune.pmd") == "PMD (au, tu-ka)");
    CHECK(app::foreignRingtoneName(nothing, "notes.txt").empty());
}
