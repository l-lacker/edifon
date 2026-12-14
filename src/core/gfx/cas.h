// The .cas project files of Yamaha's SCAS authoring tool (docs/spec/smaf-graphics.md 10): little-endian tagged
// records of numbered fields. Only the layout is known and the meaning of a few fields, so the reader gives the tree
// with every value kept, and a writer gives the same bytes back.
//
//   record   4-character tag, u32 field count, fields: u32 index, u32 length, value
//   value    a u32, a string, raw data (an embedded PNG or JPEG), a nested record, or a list (u32s and records)
//
// A value is read as a sequence of records and u32s when that reads it exactly to its end and holds a record; else it
// is kept as bytes (how the specification's measurement read 64 of the 90 reference files completely; the SCAS-MA2 2.6
// help samples need handling of some fields by version, which nothing describes).
//
// Finding codes:
//   cas.not_cas     Error    the file does not start with a record
//   cas.trailing    Note     bytes after the top record
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::gfx {

struct CasRecord;

// One part of a value read as a list: a u32 or a record.
struct CasItem {
    bool isRecord = false;
    std::uint32_t number = 0;
    std::shared_ptr<CasRecord> record;
};

struct CasValue {
    bool parsed = false;               // read as items; else bytes
    std::vector<std::uint8_t> bytes;   // when not parsed
    std::vector<CasItem> items;        // when parsed

    bool isNumber() const { return !parsed && bytes.size() == 4; }
    std::uint32_t number() const;      // a 4-byte value as a u32, 0 otherwise
};

struct CasField {
    std::uint32_t index = 0;
    CasValue value;
};

struct CasRecord {
    std::string tag;
    std::vector<CasField> fields;
    const CasField* field(std::uint32_t index) const;  // nullptr when there is none
};

struct CasProject {
    bool valid = false;
    CasRecord root;                    // "SCAS"
    std::vector<std::uint8_t> trailing;

    // What the specification names (smaf-graphics.md 10.1); empty or 0 when the file does not have it.
    std::uint32_t version = 0;         // field 0
    std::string title;                 // CTSI field 8
    std::string soundFile;             // CTSI field 35: the .mmf the project plays
    std::uint32_t tracks = 0;          // TRCK records
    std::uint32_t textEvents = 0, imageEvents = 0, rectEvents = 0;  // TXTE, IMGE, RCTE records
    std::uint32_t pictures = 0;        // embedded PNG and JPEG files
};

CasProject readCas(ByteSpan bytes, Findings* findings);
// A record tag longer than 4 characters is cut and reported (cas.write.tag_cut).
std::vector<std::uint8_t> writeCas(const CasProject& project, Findings* findings = nullptr);

// Every record with this tag in the tree, depth first.
void findCasRecords(const CasRecord& from, const char* tag, std::vector<const CasRecord*>* out);
// A string field as UTF-8 (Shift-JIS converted).
std::string casText(const CasValue& value);

}  // namespace edifon::core::gfx
