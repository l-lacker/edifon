#include "core/project/project_ext.h"

#include "core/convert/smaf_import.h"
#include "core/convert/smaf_source.h"

namespace edifon::core {

bool PieceSet::add(const std::string& name, std::vector<std::uint8_t> data) {
    if (has(name)) return false;
    index_[name] = pieces_.size();
    Piece p;
    p.name = name;
    p.data = std::move(data);
    pieces_.push_back(std::move(p));
    return true;
}

const std::vector<std::uint8_t>* PieceSet::use(const std::string& name) {
    const std::map<std::string, std::size_t>::const_iterator it = index_.find(name);
    if (it == index_.end()) return nullptr;
    pieces_[it->second].used = true;
    return &pieces_[it->second].data;
}

bool PieceSet::has(const std::string& name) const {
    return index_.find(name) != index_.end();
}

// The stubs. A type that nobody has defined yet cannot be in a song, so these are not reached today; when a type is
// defined, its module writes the real functions here (or moves them to its own file and deletes the stub).

bool voiceToJson(const Voice&, std::size_t index, json::Value*, PieceSet*, Findings* findings) {
    if (findings != nullptr) findings->warn("project.voice_not_saved", "voice " + std::to_string(index) + " cannot be saved yet");
    return false;
}
bool voiceFromJson(const json::Value&, std::size_t index, PieceSet*, std::shared_ptr<const Voice>*, Findings* findings) {
    if (findings != nullptr) findings->warn("project.voice_not_loaded", "voice " + std::to_string(index) + " cannot be loaded yet");
    return false;
}
bool sampleToJson(const Sample&, std::size_t index, json::Value*, PieceSet*, Findings* findings) {
    if (findings != nullptr) findings->warn("project.sample_not_saved", "sample " + std::to_string(index) + " cannot be saved yet");
    return false;
}
bool sampleFromJson(const json::Value&, std::size_t index, PieceSet*, std::shared_ptr<const Sample>*, Findings* findings) {
    if (findings != nullptr) findings->warn("project.sample_not_loaded", "sample " + std::to_string(index) + " cannot be loaded yet");
    return false;
}
bool scriptToJson(const Script&, std::size_t index, json::Value*, PieceSet*, Findings* findings) {
    if (findings != nullptr) findings->warn("project.script_not_saved", "script " + std::to_string(index) + " cannot be saved yet");
    return false;
}
bool scriptFromJson(const json::Value&, std::size_t index, PieceSet*, std::shared_ptr<const Script>*, Findings* findings) {
    if (findings != nullptr) findings->warn("project.script_not_loaded", "script " + std::to_string(index) + " cannot be loaded yet");
    return false;
}
// The source file is kept as its bytes: everything else in it is what import makes of them, so loading imports
// them again (conversion.md). The import is the one of the program that loads the project; if it reads a file
// differently from the one that saved it, saving only treats more parts as edited.
bool sourceToPieces(const SourceFile& source, PieceSet* pieces, Findings* findings) {
    if (!pieces->add("source/smaf", source.bytes)) {
        if (findings != nullptr) findings->warn("project.source_not_saved", "the source file of the song could not be stored");
        return false;
    }
    return true;
}
bool sourceFromPieces(PieceSet* pieces, std::shared_ptr<const SourceFile>* out, Findings* findings) {
    const std::vector<std::uint8_t>* bytes = pieces->use("source/smaf");
    Findings quiet;
    const Song song = bytes != nullptr ? importSmaf(ByteSpan(*bytes), SmafImportOptions(), &quiet) : Song();
    if (song.source == nullptr) {
        if (findings != nullptr) findings->warn("project.source_not_loaded", "the source file of the song is missing or cannot be read; saving writes every part afresh");
        return false;
    }
    *out = song.source;
    return true;
}

}  // namespace edifon::core
