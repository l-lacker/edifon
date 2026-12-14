// What the Inspector shows, without any interface: a SMAF file read into a tree of nodes (one per chunk, with the
// byte range each holds), a plain name and sentence for every chunk, the fields of a chunk as a table (name, readable
// value, the bytes the value comes from), the decoded events of a sequence, the messages of setup data, the numbers of
// a wave, and the findings of the reader in plain words. All texts go through TR(), so they are already in the user's
// language. The window (inspector.cpp) only draws what is here, and the tests (tests/app/test_inspector_model.cpp) run on
// hand-made chunks and on corpus files.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/audio/pcm.h"
#include "core/findings.h"
#include "core/smaf/container.h"
#include "core/smaf/sequence.h"
#include "core/smaf/views.h"

namespace edifon::app::inspector {

enum class NodeKind {
    File,      // the file chunk MMMD
    Chunk,     // any chunk inside it
    Crc,       // the two CRC bytes at the end of the file chunk
    Trailing,  // bytes after the file chunk
    Tail,      // bytes inside the file chunk that form no chunk
};

struct Node {
    NodeKind kind = NodeKind::Chunk;
    int parent = -1;
    int depth = 0;
    std::vector<int> children;
    core::smaf::ChunkId id = 0;
    const core::smaf::Chunk* chunk = nullptr;  // into Inspected::file; null for the nodes that are not chunks
    std::string idText;                        // "MTR\x05"
    std::string name;                          // "Score track 5"
    std::size_t begin = 0;                     // first byte: the chunk's ID
    std::size_t dataBegin = 0;                 // first byte after the ID and the size field
    std::size_t end = 0;                       // one past the last byte, never beyond the file
    int errors = 0, warnings = 0, notes = 0;   // findings that concern this node itself
    std::size_t size() const { return end - begin; }
};

// One finding of the reader, in plain words.
struct FindingRow {
    core::Severity severity = core::Severity::Note;
    std::string text;     // a sentence
    std::string detail;   // the reader's own words, for the hint
    bool hasOffset = false;
    std::size_t offset = 0;  // in the file bytes
    int node = 0;
};

// A file as it is on disk. Not copyable: the nodes point into the file tree it holds.
struct Inspected {
    Inspected() = default;
    Inspected(const Inspected&) = delete;
    Inspected& operator=(const Inspected&) = delete;

    std::string name;                       // the file's name for the strip
    std::vector<std::uint8_t> bytes;        // the file as the chunks' offsets count it (a packed file, unpacked)
    std::size_t inputSize = 0;              // what was on disk
    core::smaf::File file;
    core::smaf::GenerationInfo generation;
    std::vector<core::smaf::ScoreTrack> scores;
    core::smaf::PassLength pass;
    std::uint64_t lengthMs = 0;             // one pass of the tune, or of the phrase
    std::vector<Node> nodes;                // nodes[0] is the file chunk; a parent comes before its children
    std::vector<FindingRow> findings;       // worst first
};

// Reads the bytes. False, with a sentence in *error, when they are not a SMAF file. Never fails otherwise.
bool inspect(const std::vector<std::uint8_t>& raw, const std::string& name, Inspected* out, std::string* error);

// The innermost node that holds a byte of the file (the file node when no other does); -1 when out of range.
int nodeAt(const Inspected& in, std::size_t offset);

// "Contents information" for CNTI, "Score track 5" for MTR\x05: the name the tree shows.
std::string chunkName(core::smaf::ChunkId id);
// What the chunk is, in one sentence.
std::string chunkAbout(core::smaf::ChunkId id);

// --- the table of a node ------------------------------------------------------------------------------------------

struct Field {
    std::string name;
    std::string value;
    std::size_t offset = 0;  // the bytes the value comes from, in the file; size 0 when it comes from none
    std::size_t size = 0;
};

// A row of the setup data of a track: one message.
struct MessageRow {
    std::string kind;     // "Voice", "Wave", ...
    std::string summary;  // the voice's main parameters, the wave's number
    std::size_t offset = 0, size = 0;  // in the file
    bool isVoice = false;  // messageFields() lists its parameters
    std::shared_ptr<core::audio::Sound> wave;  // a wavetable wave: its samples, when its coding is known
};

// The named parameters of the voice in a row of the setup data's messages (empty for another kind of message): the
// place, the operators, the filter, the AL block, whatever the chip and kind of the voice store.
std::vector<Field> messageFields(const Inspected& in, int setupNode, std::size_t message);

struct EventRow {
    std::string tick;
    std::string time;      // "1.250 s"
    std::string channel;   // "3" or "-"
    std::string what;
    std::string bytes;     // the first bytes, as hex
    std::string hex;       // every byte (up to 256), for copying
    std::size_t offset = 0, size = 0;  // in the file; meaningful when inFile
    bool inFile = true;
};

// The events of a sequence, kept as the reader decoded them; a row is made when it is drawn.
struct EventTable {
    const core::smaf::Sequence* sequence = nullptr;
    const std::vector<std::uint8_t>* data = nullptr;  // the plain sequence data the events' offsets count in
    std::uint8_t format = 2;
    std::uint8_t timebase = 2;
    int channelBase = 0;           // added to the channel number of a HandyPhone track (four channels each)
    std::size_t dataOffset = 0;    // where the sequence data starts in the file
    bool inFile = true;            // false for a compressed sequence: the events' bytes are in the unpacked data
    // Events made into rows at once (a phrase's, a graphics sequence's), when there is no Sequence to make them from.
    std::vector<EventRow> rows;
    std::size_t count() const { return sequence != nullptr ? sequence->events.size() : rows.size(); }
};
EventRow eventRow(const EventTable& table, std::size_t index);

// A picture to draw: RGBA pixels, row by row.
struct PictureInfo {
    std::string label;
    int width = 0, height = 0;
    std::shared_ptr<std::vector<std::uint8_t>> rgba;
};

struct WaveInfo {
    bool present = false;
    std::string summary;                           // "ADPCM, 8000 Hz, mono, 1.25 s"
    std::shared_ptr<core::audio::Sound> sound;     // empty when the coding is not one the program decodes
};

struct Detail {
    std::string title;   // "Score track 5"
    std::string about;
    std::vector<Field> fields;
    std::vector<MessageRow> messages;
    EventTable events;
    WaveInfo wave;
    std::vector<PictureInfo> pictures;   // a graphics track's scenes, a picture or a bitmap
    std::string textTitle, text;         // a script's words
    // A sequence that is stored Huffman-coded: its bytes in the file, which the events were read from as a whole.
    bool packed = false;
    std::size_t packedBegin = 0, packedEnd = 0;
};

Detail describe(const Inspected& in, int node);

// --- helpers for the window ---------------------------------------------------------------------------------------

// "4D 4D 4D 44", at most maxBytes of them and then " ...".
std::string hexText(const std::uint8_t* data, std::size_t count, std::size_t maxBytes);
// The node's table as text for the clipboard: its title, then "name: value" lines.
std::string nodeAsText(const Detail& detail);
// "12.3 KB (12634 bytes)" or "812 bytes".
std::string sizeText(std::uint64_t bytes);
// "0:12.3" for a number of milliseconds.
std::string lengthText(std::uint64_t ms);
// The strip's sentence for the findings: "2 notes about this file", "1 warning and 3 notes", or "Nothing to report".
std::string findingsSummary(const Inspected& in);

// Peaks of a sound for a picture of the given width: for each column the lowest and highest sample of the frames it
// covers, from -1 to 1 (all channels averaged).
void waveformPeaks(const core::audio::Sound& sound, int columns, std::vector<float>* low, std::vector<float>* high);

}  // namespace edifon::app::inspector
