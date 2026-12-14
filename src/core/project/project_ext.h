// Where the project file meets the parts of a song that other modules define.
//
// Voices, samples, scripts and the source file of a song are types that are forward-declared in core/model/song.h
// and defined elsewhere. The project file has a place for each (see docs/spec/project-file.md), and the functions
// below are the extension points: the module that defines a type replaces the stub in project_ext.cpp with a real
// pair of functions. No other file of the project module has to change.
//
// A thing is saved as one JSON value (small, readable: names, numbers, settings) plus any number of binary pieces
// (sample data, wave data, anything large). Pieces belong to the thing that made them and are named
// "<kind>/<index>" or "<kind>/<index>/<detail>", for example "voice/3", "sample/0/pcm", "script/2". The source file
// uses "source" and "source/<detail>". Loading is the reverse. Both directions report trouble in Findings with
// codes starting "project." and carry on: a thing that cannot be saved or loaded becomes a null in its list, so that
// the indices of the other things stay the same.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/findings.h"
#include "core/json.h"
#include "core/model/song.h"

namespace edifon::core {

// The binary pieces of a project: name and bytes, in the order they are stored.
class PieceSet {
public:
    struct Piece {
        std::string name;
        std::vector<std::uint8_t> data;
        bool used = false;  // set when a loader asked for it; what nobody asked for is kept as unknown
    };

    // False (and nothing added) when the name is already there.
    bool add(const std::string& name, std::vector<std::uint8_t> data);
    // The bytes of a piece, or null. Marks the piece as used.
    const std::vector<std::uint8_t>* use(const std::string& name);
    bool has(const std::string& name) const;

    const std::vector<Piece>& all() const { return pieces_; }

private:
    std::vector<Piece> pieces_;
    std::map<std::string, std::size_t> index_;  // name to position: a project can have thousands of pieces
};

// A voice becomes a JSON value and pieces. False when it cannot be saved (the list then holds a null in its place).
bool voiceToJson(const Voice& voice, std::size_t index, json::Value* out, PieceSet* pieces, Findings* findings);
bool voiceFromJson(const json::Value& in, std::size_t index, PieceSet* pieces, std::shared_ptr<const Voice>* out, Findings* findings);

bool sampleToJson(const Sample& sample, std::size_t index, json::Value* out, PieceSet* pieces, Findings* findings);
bool sampleFromJson(const json::Value& in, std::size_t index, PieceSet* pieces, std::shared_ptr<const Sample>* out, Findings* findings);

bool scriptToJson(const Script& script, std::size_t index, json::Value* out, PieceSet* pieces, Findings* findings);
bool scriptFromJson(const json::Value& in, std::size_t index, PieceSet* pieces, std::shared_ptr<const Script>* out, Findings* findings);

// The file the song came from: pieces only, the JSON holds just whether there is one.
bool sourceToPieces(const SourceFile& source, PieceSet* pieces, Findings* findings);
bool sourceFromPieces(PieceSet* pieces, std::shared_ptr<const SourceFile>* out, Findings* findings);

// The graphics track (project_graphics.cpp): one JSON object with its screen size, and its bytes as the piece
// "graphics", exactly as the GTR chunk holds them.
bool graphicsToJson(const gfx::GtrTrack& track, json::Value* out, PieceSet* pieces, Findings* findings);
bool graphicsFromJson(const json::Value& in, PieceSet* pieces, std::shared_ptr<const gfx::GtrTrack>* out, Findings* findings);

}  // namespace edifon::core
