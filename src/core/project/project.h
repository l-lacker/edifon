// Edifon's own project file (.edifon): a Song, whole.
//
// A SMAF or MIDI file cannot hold what a Song has (patterns, the playlist, mute and solo, colours, names of any
// length). The project file does, and is what "Save as" offers for work in progress. The layout is in
// docs/spec/project-file.md; in short: the bytes "EDIFON", a version, a JSON part for the song, a table of named
// binary pieces, the pieces, and a CRC-32 over everything before it.
//
// Loading never fails hard. A damaged project gives what could be read and findings; a file that is not a project,
// or is of a newer major version, gives an empty song and an Error finding.
//
// Unknown keys and unknown pieces (written by a newer minor version) are not lost: loadProject hands them out in a
// ProjectExtras and saveProject writes them back when given the same object. The song has no place for them, so the
// caller keeps the extras next to the song, for as long as the document is open.
//
// Finding codes:
//   project.not_project       Error    the file does not start with EDIFON, or is too short to have a header
//   project.newer_major       Error    a newer major version; nothing was read
//   project.newer_minor       Note     a newer minor version; unknown parts were kept
//   project.truncated         Warning  the file ends before its parts do; what is there was read
//   project.checksum          Warning  the CRC-32 does not match; the content may be damaged
//   project.trailing_data     Note     bytes after the checksum were ignored
//   project.bad_table         Warning  the piece table is damaged; the pieces from there on were dropped
//   project.duplicate_piece   Warning  two pieces with one name; the first was kept
//   project.no_song           Error    the JSON part does not hold a song object
//   project.bad_field         Warning  a field of the wrong type or out of range; the default or the nearest value was used
//   project.too_many          Warning  more channels or parts than are kept
//   project.piece_damaged     Warning  a binary piece ends early; what could be read was kept
//   project.piece_missing     Warning  a piece the JSON names is not in the file
//   project.<kind>_not_saved, project.<kind>_not_loaded   Warning  voices, samples, scripts and the source file, see project_ext.h
// and the codes of json.h for the JSON part.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/json.h"
#include "core/model/song.h"

namespace edifon::core {

constexpr std::uint16_t kProjectMajor = 1;
constexpr std::uint16_t kProjectMinor = 4;  // 1.1: the graphics track; 1.2: target.phrase; 1.3: samples, scripts and voices; 1.4: MIDI tunes

struct ProjectExtras {
    // Keys this version does not know, by the place they were found: "" is the top level, then "target", "time",
    // "info", "markers", "channels/3", "patterns/0", "playlist/2". Each value is an object holding just those keys.
    // They are written back to the same place when it still exists (places are counted by position).
    std::vector<std::pair<std::string, json::Value>> unknownKeys;
    // Pieces this version does not know, in file order.
    std::vector<std::pair<std::string, std::vector<std::uint8_t>>> unknownPieces;

    // What a pattern was like when its unknown keys and pieces were read (index, fingerprint of its name, colour, length and
    // content). saveProject writes the unknown keys of "patterns/N" and the unknown pieces "pattern/N/..." back only while pattern N
    // still has that fingerprint: once it was edited, moved or removed they describe something else and are left out, with a
    // warning. Extras made by hand, without fingerprints, are written back as they are.
    std::map<int, std::uint64_t> patternFingerprints;

    bool empty() const { return unknownKeys.empty() && unknownPieces.empty(); }
};

// What loadProject learned about the file itself, for tools that show it.
struct ProjectDetails {
    std::uint16_t major = 0, minor = 0;
    std::size_t jsonBytes = 0;
    std::vector<std::pair<std::string, std::size_t>> pieces;  // name and size, in file order
    bool checksumChecked = false;
    bool checksumOk = false;
};

// The bytes of a project file. The same song with the same extras always gives the same bytes.
std::vector<std::uint8_t> saveProject(const Song& song, const ProjectExtras* extras = nullptr, Findings* findings = nullptr);

Song loadProject(ByteSpan data, Findings* findings = nullptr, ProjectExtras* extras = nullptr, ProjectDetails* details = nullptr);

}  // namespace edifon::core
