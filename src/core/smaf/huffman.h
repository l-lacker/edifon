// The Huffman coding of compressed Mobile Standard sequences (score format type 1).
//
// Layout (docs/spec/smaf-sequence.md section 6): the decoded size as a big-endian 32-bit number, then a bit stream,
// most significant bit first: the code tree in pre-order (1 = a node followed by its left and right subtree, 0 = a
// leaf followed by its 8-bit byte value), then the code of every decoded byte, then zero bits to the byte boundary.
// The root must be a node.
#pragma once
#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace edifon::core::smaf {

// A code tree. Node 0 is the root; a node with value >= 0 is a leaf.
struct HuffmanTree {
    std::vector<std::int32_t> left, right, value;
    bool empty() const { return value.empty(); }
};

struct HuffmanResult {
    bool ok = false;               // the tree was read and every declared byte decoded
    std::uint32_t declaredSize = 0;
    std::size_t bitsUsed = 0;      // tree and codes, after the 32-bit size
    bool treeBad = false;          // no valid tree (a leaf at the root, too many nodes, cut short)
    bool truncated = false;        // the bits ended before the declared size was decoded
    bool sizeLimited = false;      // the declared size was more than the bits could hold or than the limit
};

// Largest decoded sequence accepted.
constexpr std::size_t kMaxHuffmanOutput = 8u * 1024 * 1024;

// Decodes; *out receives what could be decoded. tree (may be null) receives the code tree.
HuffmanResult huffmanDecode(ByteSpan in, std::vector<std::uint8_t>* out, HuffmanTree* tree = nullptr);

// Encodes with a new Huffman code of the data, or with the given tree when it has a leaf for every byte value the
// data uses (so an edited sequence keeps its code where it can).
std::vector<std::uint8_t> huffmanEncode(ByteSpan plain, const HuffmanTree* reuse = nullptr);

}  // namespace edifon::core::smaf
