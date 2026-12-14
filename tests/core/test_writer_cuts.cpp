// Writers that cannot hold a value say so: nothing is cut or replaced without a finding.
#include "doctest.h"

#include "core/audio/wav.h"
#include "core/convert/smf_export.h"
#include "core/gfx/cas.h"
#include "core/gfx/gtr.h"
#include "core/hv/hvfiles.h"
#include "core/model/edit.h"
#include "core/project/project.h"
#include "core/smf/smf.h"
#include "core/voicefile/voice_file.h"

using namespace edifon::core;

TEST_CASE("writer cuts: the MIDI file writer") {
    smf::File f;
    smf::Track t;
    t.events.push_back(smf::noteOn(0, 0, 60, 100));
    smf::Event wide = smf::noteOn(10, 0, 62, 100);
    wide.data2 = 200;  // above 127
    t.events.push_back(wide);
    t.events.push_back(smf::noteOff(5, 0, 60, 0));  // earlier than the one before it
    f.tracks.push_back(t);
    Findings fin;
    smf::write(f, smf::WriteOptions(), &fin);
    CHECK(fin.has("smf.write.data_cut"));
    CHECK(fin.has("smf.write.out_of_order"));
    CHECK(!fin.has("smf.write.bad_division"));

    smf::File d = f;
    d.division.ticksPerQuarter = 0;
    Findings fd;
    smf::write(d, smf::WriteOptions(), &fd);
    CHECK(fd.has("smf.write.bad_division"));

    smf::File many;
    many.tracks.resize(smf::kMaxTracks + 3);
    Findings fm;
    smf::write(many, smf::WriteOptions(), &fm);
    CHECK(fm.has("smf.write.too_many_tracks"));

    Findings clean;
    smf::File ok;
    ok.tracks.push_back(smf::Track());
    ok.tracks[0].events.push_back(smf::noteOn(0, 0, 60, 100));
    smf::write(ok, smf::WriteOptions(), &clean);
    CHECK(clean.empty());
}

TEST_CASE("writer cuts: the song exporter says what a MIDI file could not hold") {
    Song s = makeEmptySong(Target());
    Note n;
    n.start = 0;
    n.length = 100;
    n.key = 60;
    n.velocity = 0;  // the song's notes have 1 to 127
    addNote(editPart(s, 0, 0), n);
    n.start = -5;
    n.velocity = 90;
    addNote(editPart(s, 0, 1), n);
    setControl(editPart(s, 0, 0), kControlPan, 10, 200);
    s.channels[2].volume = 250;
    Findings fin;
    exportSmf(s, SmfExportOptions(), &fin);
    CHECK(fin.has("convert.smf.value_cut"));
    CHECK(fin.has("convert.smf.tick_cut"));
    Findings clean;
    exportSmf(makeEmptySong(Target()), SmfExportOptions(), &clean);
    CHECK(!clean.has("convert.smf.value_cut"));
    CHECK(!clean.has("convert.smf.tick_cut"));
}

TEST_CASE("writer cuts: voice file names, script and voice fields, CAS tags, graphics tracks and WAV") {
    {
        ByteWriter w;
        Findings f;
        voicefile::writeNameField(w, "a name that is much longer than sixteen", nullptr, &f);
        CHECK(f.has("voicefile.write.name_cut"));
        CHECK(w.size() == 16);
        Findings g;
        voicefile::writeNameField(w, "caf\xC3\xA9", nullptr, &g);
        CHECK(g.has("voicefile.write.name_cut"));
        Findings h;
        voicefile::writeNameField(w, "Plain", nullptr, &h);
        CHECK(h.empty());
    }
    {
        hv::HvVoiceFile file;
        hv::HvVoice v;
        v.name.assign(20, 'x');
        v.params.assign(47, 1);
        file.voices.push_back(v);
        Findings f;
        hv::writeHvVoiceFile(file, &f);
        CHECK(f.has("hv.write.field_cut"));
        file.voices[0].name.assign(16, 'x');
        Findings g;
        hv::writeHvVoiceFile(file, &g);
        CHECK(g.empty());
    }
    {
        gfx::CasProject p;
        p.valid = true;
        p.root.tag = "SCAS";
        gfx::CasField field;
        field.index = 1;
        field.value.bytes.assign(4, 0);
        p.root.fields.push_back(field);
        Findings ok;
        gfx::writeCas(p, &ok);
        CHECK(ok.empty());
        p.root.tag = "TOOLONG";
        Findings f;
        gfx::writeCas(p, &f);
        CHECK(f.has("cas.write.tag_cut"));
    }
    {
        gfx::GtrTrack t;
        t.headerOk = true;
        t.options.assign(300, 0);
        Findings f;
        gfx::encodeGtr(t, &f);
        CHECK(f.has("gtr.write.value_cut"));
        t.options.assign(10, 0);
        Findings g;
        gfx::encodeGtr(t, &g);
        CHECK(g.empty());
    }
    {
        audio::Sound s;
        s.rate = 8000;
        s.channels = 2;
        s.samples.assign(5, 0);  // not whole frames
        Findings f;
        audio::writeWav(s, &f);
        CHECK(f.has("wav.write.partial_frame"));
        s.channels = 0;
        Findings g;
        audio::writeWav(s, &g);
        CHECK(g.has("wav.write.channels"));
        s.channels = 1;
        Findings h;
        audio::writeWav(s, &h);
        CHECK(h.empty());
    }
}

TEST_CASE("writer cuts: a piece name over 65535 bytes in a project") {
    Song s = makeEmptySong(Target());
    ProjectExtras extras;
    extras.unknownPieces.push_back(std::make_pair(std::string(70000, 'n'), std::vector<std::uint8_t>(3, 1)));
    Findings f;
    saveProject(s, &extras, &f);
    CHECK(f.has("project.name_cut"));
}
