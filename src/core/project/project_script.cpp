// A song's speech scripts in the project file: see project_ext.h and docs/spec/project-file.md ("Scripts").
//
// A script is one JSON object: its number, its dialect and its text. What the file it came from carried (the script's
// bytes as stored, the voice parameter block) are pieces, so that a ringtone saved again writes them unchanged. Text
// that JSON cannot hold exactly (bytes that are not UTF-8) goes into a piece as well.
#include "core/model/script.h"
#include "core/project/project_ext.h"

namespace edifon::core {

namespace {

using json::Value;

const char* dialectCode(ScriptDialect d) {
    switch (d) {
        case ScriptDialect::Japanese: return "J";
        case ScriptDialect::Global: return "G";
        case ScriptDialect::Chinese: return "C";
        case ScriptDialect::Korean: return "K";
        default: return "";
    }
}

bool dialectOfCode(const std::string& s, ScriptDialect* out) {
    if (s == "J") *out = ScriptDialect::Japanese;
    else if (s == "G") *out = ScriptDialect::Global;
    else if (s == "C") *out = ScriptDialect::Chinese;
    else if (s == "K") *out = ScriptDialect::Korean;
    else if (s.empty()) *out = ScriptDialect::Unknown;
    else return false;
    return true;
}

// True when the text comes back from the JSON part as it went in: the writer puts U+FFFD for bytes that are not UTF-8.
bool jsonKeeps(const std::string& text) {
    return json::parse(json::write(Value::string(text))).asString() == text;
}

}  // namespace

bool scriptToJson(const Script& script, std::size_t index, json::Value* out, PieceSet* pieces, Findings* findings) {
    const std::string base = "script/" + std::to_string(index);
    Value o = Value::object();
    o.set("number", Value::integer(script.number));
    o.set("dialect", Value::string(dialectCode(script.dialect)));
    bool ok = true;
    if (jsonKeeps(script.text)) {
        o.set("text", Value::string(script.text));
    } else {
        o.set("textPiece", Value::string(base + "/text"));
        ok = pieces->add(base + "/text", std::vector<std::uint8_t>(script.text.begin(), script.text.end()));
    }
    if (!script.fileBytes.empty()) {
        o.set("file", Value::string(base + "/file"));
        ok = pieces->add(base + "/file", script.fileBytes) && ok;
    }
    if (!script.voiceBlock.empty()) {
        o.set("voices", Value::string(base + "/voices"));
        ok = pieces->add(base + "/voices", script.voiceBlock) && ok;
    }
    if (!ok) {
        if (findings != nullptr) findings->warn("project.script_not_saved", "script " + std::to_string(index) + ": its pieces' names are taken");
        return false;
    }
    *out = o;
    return true;
}

bool scriptFromJson(const json::Value& in, std::size_t index, PieceSet* pieces, std::shared_ptr<const Script>* out, Findings* findings) {
    const std::string where = "scripts/" + std::to_string(index);
    const std::string base = "script/" + std::to_string(index);
    if (!in.isObject()) {
        if (findings != nullptr) findings->warn("project.script_not_loaded", where + ": an object was expected");
        return false;
    }
    auto script = std::make_shared<Script>();
    const Value& number = in.get("number");
    if (number.isInteger() && number.asInt() >= 0 && number.asInt() <= 63) {
        script->number = (std::int32_t)number.asInt();
    } else if (in.find("number") != nullptr && findings != nullptr) {
        findings->warn("project.bad_field", where + "/number: not 0 to 63; 0 was taken");
    }
    if (in.find("dialect") != nullptr && !dialectOfCode(in.get("dialect").asString(), &script->dialect) && findings != nullptr)
        findings->warn("project.bad_field", where + "/dialect: not a known dialect; Japanese was taken");
    if (in.find("textPiece") != nullptr) {
        const std::vector<std::uint8_t>* text = pieces->use(base + "/text");
        if (text == nullptr) {
            if (findings != nullptr) findings->warn("project.script_not_loaded", where + ": the piece with its text is missing");
            return false;
        }
        script->text.assign(text->begin(), text->end());
    } else {
        script->text = in.get("text").asString();
    }
    if (in.find("file") != nullptr) {
        const std::vector<std::uint8_t>* bytes = pieces->use(base + "/file");
        if (bytes != nullptr) script->fileBytes = *bytes;
        else if (findings != nullptr) findings->warn("project.piece_missing", where + ": the bytes the file stored are missing; they are made again from the text");
    }
    if (in.find("voices") != nullptr) {
        const std::vector<std::uint8_t>* block = pieces->use(base + "/voices");
        if (block != nullptr) script->voiceBlock = *block;
        else if (findings != nullptr) findings->warn("project.piece_missing", where + ": the voice parameter block is missing");
    }
    *out = script;
    return true;
}

}  // namespace edifon::core
