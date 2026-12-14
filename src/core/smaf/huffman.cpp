#include "core/smaf/huffman.h"

#include <algorithm>
#include <utility>

namespace edifon::core::smaf {

namespace {

constexpr std::size_t kMaxNodes = 511;

struct BitReader {
    ByteSpan in;
    std::size_t bit = 0;  // from the start of in
    bool ended = false;
    int get() {
        if (bit >= in.size * 8) {
            ended = true;
            return 0;
        }
        const int v = (in[bit >> 3] >> (7 - (bit & 7))) & 1;
        bit++;
        return v;
    }
};

struct BitWriter {
    std::vector<std::uint8_t>* out;
    int used = 8;  // bits used in the last byte
    void put(int v) {
        if (used == 8) {
            out->push_back(0);
            used = 0;
        }
        if (v) out->back() |= (std::uint8_t)(0x80 >> used);
        used++;
    }
    void put8(std::uint8_t b) {
        for (int k = 7; k >= 0; k--) put((b >> k) & 1);
    }
};

// Pre-order tree reading without recursion, so that a hostile tree cannot exhaust the stack.
bool readTree(BitReader* r, HuffmanTree* t) {
    t->left.clear();
    t->right.clear();
    t->value.clear();
    struct Pending { std::int32_t node; int side; };  // the side of node still to fill
    std::vector<Pending> stack;
    auto add = [&]() -> std::int32_t {
        t->left.push_back(-1);
        t->right.push_back(-1);
        t->value.push_back(-1);
        return (std::int32_t)t->value.size() - 1;
    };
    std::int32_t cur = add();
    for (;;) {
        if (t->value.size() > kMaxNodes) return false;
        const int isNode = r->get();
        if (r->ended) return false;
        if (isNode) {
            stack.push_back({cur, 0});
            const std::int32_t c = add();
            t->left[cur] = c;
            cur = c;
            continue;
        }
        int v = 0;
        for (int k = 0; k < 8; k++) v = (v << 1) | r->get();
        if (r->ended) return false;
        t->value[cur] = v;
        if (cur == 0) return false;  // a leaf at the root is no tree for the middleware
        // go up to the first node whose right side is still empty
        for (;;) {
            if (stack.empty()) return true;
            Pending& p = stack.back();
            if (p.side == 0) {
                p.side = 1;
                const std::int32_t c = add();
                t->right[p.node] = c;
                cur = c;
                break;
            }
            stack.pop_back();
        }
    }
}

void codes(const HuffmanTree& t, std::vector<std::vector<std::uint8_t>>* table) {
    table->assign(256, std::vector<std::uint8_t>());
    struct Item { std::int32_t node; std::vector<std::uint8_t> path; };
    std::vector<Item> stack;
    stack.push_back({0, {}});
    while (!stack.empty()) {
        Item it = std::move(stack.back());
        stack.pop_back();
        if (it.node < 0 || it.node >= (std::int32_t)t.value.size()) continue;
        if (t.value[it.node] >= 0) {
            if ((*table)[t.value[it.node]].empty()) (*table)[t.value[it.node]] = it.path;
            continue;
        }
        Item l{t.left[it.node], it.path};
        l.path.push_back(0);
        Item r{t.right[it.node], it.path};
        r.path.push_back(1);
        stack.push_back(std::move(r));
        stack.push_back(std::move(l));
    }
}

void writeTree(const HuffmanTree& t, BitWriter* w) {
    std::vector<std::int32_t> stack;
    stack.push_back(0);
    while (!stack.empty()) {
        const std::int32_t n = stack.back();
        stack.pop_back();
        if (t.value[n] >= 0) {
            w->put(0);
            w->put8((std::uint8_t)t.value[n]);
        } else {
            w->put(1);
            stack.push_back(t.right[n]);
            stack.push_back(t.left[n]);
        }
    }
}

// A tree whose every node has two children inside it, and no more nodes than a code of 256 values needs.
bool usable(const HuffmanTree& t) {
    const std::size_t n = t.value.size();
    if (n == 0 || n > kMaxNodes || t.left.size() != n || t.right.size() != n || t.value[0] >= 0) return false;
    for (std::size_t i = 0; i < n; i++) {
        if (t.value[i] > 255) return false;
        if (t.value[i] >= 0) continue;
        if (t.left[i] <= (std::int32_t)i || t.right[i] <= (std::int32_t)i || t.left[i] >= (std::int32_t)n || t.right[i] >= (std::int32_t)n) return false;
    }
    return true;
}

HuffmanTree buildTree(ByteSpan plain) {
    std::uint64_t freq[256] = {};
    for (std::size_t i = 0; i < plain.size; i++) freq[plain[i]]++;
    HuffmanTree t;
    // nodes are built bottom-up in a scratch list, then renumbered with the root first
    struct Node { std::uint64_t weight; std::int32_t left, right, value; std::uint32_t order; };
    std::vector<Node> nodes;
    std::vector<std::int32_t> live;
    for (int v = 0; v < 256; v++)
        if (freq[v] != 0) {
            nodes.push_back({freq[v], -1, -1, v, (std::uint32_t)nodes.size()});
            live.push_back((std::int32_t)nodes.size() - 1);
        }
    // the root has to be a node: give a lone value (or none) a partner
    while (live.size() < 2) {
        int v = 0;
        while (v < 255 && freq[v] != 0) v++;
        freq[v] = 1;
        nodes.push_back({0, -1, -1, v, (std::uint32_t)nodes.size()});
        live.push_back((std::int32_t)nodes.size() - 1);
    }
    while (live.size() > 1) {
        // the two lightest, ties by order of creation, so that the code does not depend on the sort
        std::sort(live.begin(), live.end(), [&](std::int32_t a, std::int32_t b) {
            if (nodes[a].weight != nodes[b].weight) return nodes[a].weight < nodes[b].weight;
            return nodes[a].order < nodes[b].order;
        });
        const std::int32_t a = live[0], b = live[1];
        nodes.push_back({nodes[a].weight + nodes[b].weight, a, b, -1, (std::uint32_t)nodes.size()});
        live.erase(live.begin(), live.begin() + 2);
        live.push_back((std::int32_t)nodes.size() - 1);
    }
    // renumber in pre-order
    std::vector<std::int32_t> newOf(nodes.size(), -1);
    std::vector<std::int32_t> order;
    std::vector<std::int32_t> todo = {live[0]};
    while (!todo.empty()) {
        const std::int32_t n = todo.back();
        todo.pop_back();
        newOf[n] = (std::int32_t)order.size();
        order.push_back(n);
        if (nodes[n].value < 0) {
            todo.push_back(nodes[n].right);
            todo.push_back(nodes[n].left);
        }
    }
    for (std::int32_t n : order) {
        t.value.push_back(nodes[n].value);
        t.left.push_back(nodes[n].value < 0 ? newOf[nodes[n].left] : -1);
        t.right.push_back(nodes[n].value < 0 ? newOf[nodes[n].right] : -1);
    }
    return t;
}

}  // namespace

HuffmanResult huffmanDecode(ByteSpan in, std::vector<std::uint8_t>* out, HuffmanTree* treeOut) {
    HuffmanResult res;
    out->clear();
    HuffmanTree local;
    HuffmanTree* t = treeOut != nullptr ? treeOut : &local;
    t->left.clear();
    t->right.clear();
    t->value.clear();
    if (in.size < 5) {
        res.treeBad = true;
        return res;
    }
    res.declaredSize = ((std::uint32_t)in[0] << 24) | ((std::uint32_t)in[1] << 16) | ((std::uint32_t)in[2] << 8) | in[3];
    BitReader r{in.sub(4, in.size - 4)};
    if (!readTree(&r, t)) {
        t->left.clear();
        t->right.clear();
        t->value.clear();
        res.treeBad = true;
        res.bitsUsed = r.bit;
        return res;
    }
    // every decoded byte takes at least one bit, so the bits left bound the size before anything is allocated
    std::size_t want = res.declaredSize;
    const std::size_t bitsLeft = r.in.size * 8 - r.bit;
    if (want > bitsLeft) { want = bitsLeft; res.sizeLimited = true; }
    if (want > kMaxHuffmanOutput) { want = kMaxHuffmanOutput; res.sizeLimited = true; }
    out->reserve(want);
    for (std::size_t i = 0; i < want; i++) {
        std::int32_t n = 0;
        while (t->value[n] < 0) {
            const int b = r.get();
            if (r.ended) break;
            n = b ? t->right[n] : t->left[n];
        }
        if (r.ended) {
            res.truncated = true;
            break;
        }
        out->push_back((std::uint8_t)t->value[n]);
    }
    res.bitsUsed = r.bit;
    res.ok = !res.truncated && !res.sizeLimited;
    return res;
}

std::vector<std::uint8_t> huffmanEncode(ByteSpan plain, const HuffmanTree* reuse) {
    std::vector<std::vector<std::uint8_t>> table;
    HuffmanTree fresh;
    const HuffmanTree* t = nullptr;
    if (reuse != nullptr && usable(*reuse)) {
        codes(*reuse, &table);
        bool covers = true;
        for (std::size_t i = 0; i < plain.size && covers; i++) covers = !table[plain[i]].empty();
        if (covers) t = reuse;
    }
    if (t == nullptr) {
        fresh = buildTree(plain);
        codes(fresh, &table);
        t = &fresh;
    }
    std::vector<std::uint8_t> out;
    const std::uint32_t n = (std::uint32_t)plain.size;
    for (int s = 24; s >= 0; s -= 8) out.push_back((std::uint8_t)(n >> s));
    BitWriter w{&out};
    writeTree(*t, &w);
    for (std::size_t i = 0; i < plain.size; i++)
        for (std::uint8_t b : table[plain[i]]) w.put(b);
    return out;
}

}  // namespace edifon::core::smaf
