// The voices of the project file and of the clipboard: see project_ext.h, voice_text.h and
// docs/spec/project-file.md ("Voices").
//
// A voice is kept twice over: as the readable values of its parameter table (core/model/voice.h), and as the
// voice message a SMAF file would carry (core/smaf/voice_msg.h), which holds every bit, the unknown ones included.
// Loading decodes the message and then applies the values over it, so that the two agree for a file Edifon wrote
// and a value changed by hand in the text wins. Without a message (a voice typed by hand) the values go onto a
// plain voice of the kind.
#include <cstdio>
#include <cstring>

#include "core/model/voice.h"
#include "core/project/project_ext.h"
#include "core/project/voice_text.h"
#include "core/smaf/voice_msg.h"
#include "core/voicewave.h"

namespace edifon::core {
namespace {

using smaf::decodeVoiceMessage;
using smaf::encodeVoiceMessage;

const VoiceKind kKinds[] = {VoiceKind::Fm, VoiceKind::Wave, VoiceKind::AlFm, VoiceKind::AlWave, VoiceKind::Raw};

bool kindFromName(const std::string& name, VoiceKind* out) {
    for (VoiceKind k : kKinds)
        if (name == voiceKindName(k)) {
            *out = k;
            return true;
        }
    return false;
}

bool knownChip(std::int64_t chip) {
    return chip == 1 || chip == 2 || chip == 3 || chip == 5 || chip == 7;
}

bool hasOperators(VoiceKind kind) {
    return kind == VoiceKind::Fm || kind == VoiceKind::AlFm;
}

// How many operators the text lists: those the voice stores.
int listedOperators(const Voice& v) {
    if (!hasOperators(v.kind)) return 0;
    const int stored = v.fm.storedOperators;
    const int count = operatorCount(v);
    const int n = stored > count ? stored : count;
    return n < 1 ? 1 : (n > 4 ? 4 : n);
}

std::string toHex(const std::vector<std::uint8_t>& data) {
    static const char digits[] = "0123456789ABCDEF";
    std::string s;
    s.reserve(data.size() * 3);
    for (std::size_t i = 0; i < data.size(); i++) {
        if (i > 0) s += ' ';
        s += digits[data[i] >> 4];
        s += digits[data[i] & 15];
    }
    return s;
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

// Pairs of hex digits, blanks between them allowed. False on anything else.
bool fromHex(const std::string& s, std::vector<std::uint8_t>* out) {
    out->clear();
    int high = -1;
    for (char c : s) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (high >= 0) return false;
            continue;
        }
        const int d = hexDigit(c);
        if (d < 0) return false;
        if (high < 0) high = d;
        else {
            out->push_back((std::uint8_t)(high * 16 + d));
            high = -1;
        }
    }
    return high < 0;
}

json::Value valuesOf(const Voice& v, const std::vector<VoiceParamInfo>& params, bool operatorGroup, int op) {
    json::Value o = json::Value::object();
    for (const VoiceParamInfo& p : params) {
        if (p.hidden || (p.group == ParamGroup::Operator) != operatorGroup) continue;
        o.set(p.key, json::Value::integer(voiceParam(v, p.id, op)));
    }
    return o;
}

// The JSON of a voice; the message goes into "message" as hex when there are no pieces to put it in.
json::Value toJson(const Voice& v, std::vector<std::uint8_t>* message) {
    json::Value o = json::Value::object();
    o.set("name", json::Value::string(v.name));
    o.set("chip", json::Value::integer((int)v.chip));
    o.set("kind", json::Value::string(voiceKindName(v.kind)));
    const std::vector<VoiceParamInfo> params = voiceParams(v.chip, v.kind);
    o.set("values", valuesOf(v, params, false, 0));
    if (hasOperators(v.kind)) {
        json::Value ops = json::Value::array();
        for (int op = 0; op < listedOperators(v); op++) ops.push(valuesOf(v, params, true, op));
        o.set("operators", ops);
    }
    const std::vector<std::uint8_t> m = encodeVoiceMessage(v);
    if (message != nullptr) *message = m;
    else if (!m.empty()) o.set("message", json::Value::string(toHex(m)));
    return o;
}

void applyValues(Voice* v, const std::vector<VoiceParamInfo>& params, const json::Value& values, bool operatorGroup, int op) {
    if (!values.isObject()) return;
    for (const VoiceParamInfo& p : params) {
        if ((p.group == ParamGroup::Operator) != operatorGroup) continue;
        const json::Value* x = values.find(p.key);
        if (x == nullptr || !x->isNumber()) continue;
        std::int64_t n = x->asInt();
        if (n < p.minimum) n = p.minimum;
        if (n > p.maximum) n = p.maximum;
        if (voiceParam(*v, p.id, op) != (int)n) setVoiceParam(v, p.id, (int)n, op);
    }
}

// The voice of a JSON value; message is the voice message from wherever it was kept (may be empty).
bool fromJson(const json::Value& in, const std::vector<std::uint8_t>& message, const std::string& where, Voice* out, Findings* findings) {
    if (!in.isObject()) {
        if (findings != nullptr) findings->warn("project.voice_not_loaded", where + " is not an object");
        return false;
    }
    const std::int64_t chipNumber = in.get("chip").asInt(-1);
    VoiceKind kind = VoiceKind::Fm;
    if (!knownChip(chipNumber) || !kindFromName(in.get("kind").asString(), &kind)) {
        if (findings != nullptr) findings->warn("project.voice_not_loaded", where + " has no chip or kind Edifon knows");
        return false;
    }
    const Chip chip = (Chip)chipNumber;
    const json::Value& ops = in.get("operators");
    Voice v;
    bool decoded = false;
    if (!message.empty()) {
        Findings local;
        decoded = decodeVoiceMessage(ByteSpan(message), &v, &local) && v.chip == chip && v.kind == kind;
        if (!decoded && findings != nullptr) findings->warn("project.voice_message", where + ": the voice message does not match; the values are used alone");
    }
    if (!decoded) {
        if (kind == VoiceKind::Raw) {
            if (findings != nullptr) findings->warn("project.voice_not_loaded", where + " is a raw voice without its message");
            return false;
        }
        v = makeVoice(chip, kind, ops.size() > 2 ? 4 : 2);
    }
    const std::vector<VoiceParamInfo> params = voiceParams(chip, kind);
    applyValues(&v, params, in.get("values"), false, 0);
    if (hasOperators(kind))
        for (std::size_t op = 0; op < ops.size() && op < 4; op++) applyValues(&v, params, ops.at(op), true, (int)op);
    // a four-operator algorithm needs its four operators stored
    if (hasOperators(kind) && algorithmOperators(v.fm.alg) > v.fm.storedOperators) v.fm.storedOperators = (std::uint8_t)algorithmOperators(v.fm.alg);
    v.name = in.get("name").asString();
    if (!decoded && !clampVoice(&v, chip)) {
        if (findings != nullptr) findings->warn("project.voice_not_loaded", where + " is a kind of voice its chip cannot play");
        return false;
    }
    *out = v;
    return true;
}

}  // namespace

bool voiceToJson(const Voice& voice, std::size_t index, json::Value* out, PieceSet* pieces, Findings* findings) {
    std::vector<std::uint8_t> message;
    json::Value o = toJson(voice, &message);
    if (!message.empty()) {
        const std::string name = "voice/" + std::to_string(index);
        if (!pieces->add(name, message)) {
            if (findings != nullptr) findings->warn("project.voice_not_saved", "a piece named " + name + " is there already");
            return false;
        }
        o.set("piece", json::Value::string(name));
    } else if (voice.kind == VoiceKind::Raw) {
        if (findings != nullptr) findings->warn("project.voice_not_saved", "voice " + std::to_string(index) + " is a raw voice that cannot be written");
        return false;
    }
    *out = o;
    return true;
}

bool voiceFromJson(const json::Value& in, std::size_t index, PieceSet* pieces, std::shared_ptr<const Voice>* out, Findings* findings) {
    std::vector<std::uint8_t> message;
    const std::string piece = in.get("piece").asString();
    if (!piece.empty()) {
        const std::vector<std::uint8_t>* bytes = pieces->use(piece);
        if (bytes != nullptr) message = *bytes;
        else if (findings != nullptr) findings->warn("project.piece_missing", "the piece " + piece + " of voice " + std::to_string(index) + " is missing");
    }
    Voice v;
    if (!fromJson(in, message, "voice " + std::to_string(index), &v, findings)) return false;
    *out = std::make_shared<const Voice>(std::move(v));
    return true;
}

std::string voiceToText(const Voice& voice) {
    json::Value o = json::Value::object();
    o.set("edifon", json::Value::string("voice"));
    const json::Value v = toJson(voice, nullptr);
    for (std::size_t i = 0; i < v.keys().size(); i++) o.set(v.keys()[i], v.values()[i]);
    if (voice.carriedWave && playsRamWave(voice)) {
        json::Value wave = json::Value::object();
        wave.set("name", json::Value::string(voice.carriedWave->name));
        wave.set("flags", json::Value::integer(voice.carriedWave->fileHeader.empty() ? 0 : voice.carriedWave->fileHeader[0]));
        wave.set("bytes", json::Value::string(toHex(voice.carriedWave->fileWave)));
        o.set("wave", wave);
    }
    json::WriteOptions w;
    w.indent = true;
    return json::write(o, w);
}

bool voiceFromText(const std::string& text, Voice* out, Findings* findings) {
    if (text.size() > 256 * 1024) {  // a wave of 64 KB, the most a voice can address, is 192 KB of hex
        if (findings != nullptr) findings->error("voice.text.not_voice", "the text is too long to be a voice");
        return false;
    }
    Findings local;
    const json::Value in = json::parse(text, &local);
    if (!in.isObject() || in.get("edifon").asString() != "voice") {
        if (findings != nullptr) findings->error("voice.text.not_voice", "the text is not a voice copied from Edifon");
        return false;
    }
    std::vector<std::uint8_t> message;
    const json::Value& m = in.get("message");
    if (m.isString() && !fromHex(m.asString(), &message)) {
        message.clear();
        if (findings != nullptr) findings->warn("project.voice_message", "the voice message is not hex; the values are used alone");
    }
    if (!fromJson(in, message, "the voice", out, findings)) return false;
    out->carriedWave.reset();
    const json::Value& wave = in.get("wave");
    std::vector<std::uint8_t> bytes;
    if (playsRamWave(*out) && wave.isObject() && fromHex(wave.get("bytes").asString(), &bytes) && !bytes.empty())
        out->carriedWave = makeCarriedWave(wave.get("name").asString(), out->wave.waveId, (std::uint8_t)(wave.get("flags").asInt(0) & 0xFF), bytes);
    return true;
}

}  // namespace edifon::core
