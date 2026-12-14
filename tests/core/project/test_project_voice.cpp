#include "doctest.h"

#include <string>

#include "core/json.h"
#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/project/project.h"
#include "core/model/voice.h"
#include "core/project/project_ext.h"
#include "core/project/voice_text.h"
#include "core/smaf/voice_msg.h"
#include "core/voices/voice_test_util.h"

using namespace edifon::core;
using edifon::core::smaf::encodeVoiceMessage;

namespace {

struct Case {
    Chip chip;
    VoiceKind kind;
};
const Case kCases[] = {{Chip::MA1, VoiceKind::Fm},   {Chip::MA2, VoiceKind::Fm},     {Chip::MA3, VoiceKind::Fm},
                       {Chip::MA3, VoiceKind::Wave}, {Chip::MA5, VoiceKind::Fm},     {Chip::MA5, VoiceKind::Wave},
                       {Chip::MA5, VoiceKind::AlFm}, {Chip::MA5, VoiceKind::AlWave}, {Chip::MA7, VoiceKind::Raw},
                       {Chip::MA7, VoiceKind::Fm},   {Chip::MA7, VoiceKind::Wave}};

Voice randomVoice(const Case& c, voicetest::Rng& rng, int i) {
    Voice v = makeVoice(c.chip, c.kind, (i & 1) ? 4 : 2);
    for (const VoiceParamInfo& p : voiceParams(c.chip, c.kind))
        for (int k = 0; k < (p.group == ParamGroup::Operator ? 4 : 1); k++) setVoiceParam(&v, p.id, rng.range(p.minimum, p.maximum), k);
    if (c.kind == VoiceKind::Raw) {
        v.extra.resize(1 + rng.below(60));
        for (std::uint8_t& b : v.extra) b = (std::uint8_t)rng.next();
        v.rawType = (std::uint8_t)(0x10 | rng.below(0xF0));
    }
    clampVoice(&v, c.chip);
    v.name = i % 3 == 0 ? std::string() : "Voice \"" + std::to_string(i) + "\"";
    return v;
}

}  // namespace

TEST_CASE("project voices: every legal voice comes back the same, through pieces and through text") {
    voicetest::Rng rng{0xC0FFEE};
    for (const Case& c : kCases) {
        for (int i = 0; i < 120; i++) {
            const Voice v = randomVoice(c, rng, i);
            const int chipNumber = (int)c.chip, kindNumber = (int)c.kind;
            CAPTURE(chipNumber);
            CAPTURE(kindNumber);
            PieceSet pieces;
            json::Value j;
            Findings f;
            REQUIRE(voiceToJson(v, 7, &j, &pieces, &f));
            CHECK(pieces.has("voice/7"));
            // through the written JSON, as a project file does
            const json::Value again = json::parse(json::write(j));
            std::shared_ptr<const Voice> back;
            REQUIRE(voiceFromJson(again, 7, &pieces, &back, &f));
            CHECK(*back == v);
            CHECK(encodeVoiceMessage(*back) == encodeVoiceMessage(v));
            CHECK(f.empty());

            Voice t;
            REQUIRE(voiceFromText(voiceToText(v), &t, &f));
            CHECK(t == v);
            CHECK(encodeVoiceMessage(t) == encodeVoiceMessage(v));
        }
    }
}

TEST_CASE("project voices: the values win over the message, clamped; without a message the values make the voice") {
    Voice v = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    v.name = "Bell";
    std::string text = voiceToText(v);
    CHECK(text.find("\"edifon\": \"voice\"") != std::string::npos);
    CHECK(text.find("\"ALG\"") != std::string::npos);

    json::Value j = json::parse(text);
    json::Value values = j.get("values");
    values.set("ALG", json::Value::integer(99));  // beyond the range: clamped to 7
    j.set("values", values);
    json::Value ops = j.get("operators");
    REQUIRE(ops.size() == 4);
    json::Value op2 = ops.at(1);
    op2.set("AR", json::Value::integer(3));
    json::Value newOps = json::Value::array();
    for (std::size_t i = 0; i < ops.size(); i++) newOps.push(i == 1 ? op2 : ops.at(i));
    j.set("operators", newOps);
    Voice back;
    REQUIRE(voiceFromText(json::write(j), &back));
    CHECK(voiceParam(back, VoiceParam::Alg) == 7);
    CHECK(voiceParam(back, VoiceParam::Ar, 1) == 3);
    CHECK(back.name == "Bell");

    // no message at all: a plain voice of the kind with these values
    j.erase("message");
    Voice typed;
    REQUIRE(voiceFromText(json::write(j), &typed));
    CHECK(typed.chip == Chip::MA5);
    CHECK(typed.kind == VoiceKind::Fm);
    CHECK(voiceParam(typed, VoiceParam::Ar, 1) == 3);

    // a two-operator voice given a four-operator algorithm by hand stores four operators
    Voice two = makeVoice(Chip::MA3, VoiceKind::Fm, 2);
    json::Value t2 = json::parse(voiceToText(two));
    json::Value v2 = t2.get("values");
    v2.set("ALG", json::Value::integer(4));
    t2.set("values", v2);
    Voice four;
    REQUIRE(voiceFromText(json::write(t2), &four));
    CHECK(operatorCount(four) == 4);
    CHECK(four.fm.storedOperators == 4);

    // a message of another kind is not used
    j.set("message", json::Value::string("F0 43"));
    Findings f;
    REQUIRE(voiceFromText(json::write(j), &typed, &f));
    CHECK(f.has("project.voice_message"));
}

TEST_CASE("project voices: text that is not a voice is refused and leaves the voice alone") {
    Voice keep = makeVoice(Chip::MA3, VoiceKind::Fm);
    keep.name = "Keep";
    const char* bad[] = {"", "hello", "{}", "{\"edifon\": \"song\"}", "{\"edifon\": \"voice\", \"chip\": 4, \"kind\": \"FM\"}",
                         "{\"edifon\": \"voice\", \"chip\": 5, \"kind\": \"organ\"}", "{\"edifon\": \"voice\", \"chip\": 7, \"kind\": \"raw\"}", "[1, 2",
                         "{\"edifon\": \"voice\", \"chip\": 2, \"kind\": \"wave\"}"};
    for (const char* t : bad) {
        Voice v = keep;
        Findings f;
        CHECK_FALSE(voiceFromText(t, &v, &f));
        CHECK(v == keep);
        CHECK(!f.empty());
    }
    // damaged text never crashes
    voicetest::Rng rng{77};
    const std::string good = voiceToText(makeVoice(Chip::MA7, VoiceKind::Wave));
    for (int i = 0; i < 300; i++) {
        voicetest::Bytes b(good.begin(), good.end());
        voicetest::damage(b, rng);
        Voice v;
        voiceFromText(std::string(b.begin(), b.end()), &v);
    }
}

TEST_CASE("project voices: a tune's own voices are saved and loaded with it") {
    voicetest::Rng rng{0xABC};
    Target target;
    target.chip = Chip::MA5;
    Song s = makeEmptySong(target);
    addVoice(s, randomVoice(kCases[4], rng, 1));
    addVoice(s, randomVoice(kCases[5], rng, 2));
    addVoice(s, randomVoice(kCases[6], rng, 3));
    s.channels[0].voice = VoiceRef::song(2);
    Findings f;
    const std::vector<std::uint8_t> data = saveProject(s, nullptr, &f);
    CHECK_FALSE(f.has("project.voice_not_saved"));
    Findings g;
    const Song back = loadProject(ByteSpan(data), &g);
    CHECK(describeDifference(s, back) == "");
    REQUIRE(back.voices.size() == 3);
    CHECK(*back.voices[2] == *s.voices[2]);
}
