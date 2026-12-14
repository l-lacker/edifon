#include "app/windows/browser/browser_tree.h"

#include <utility>

#include "platform/path.h"

namespace edifon::app::browser {
namespace {

std::string trimSeparator(const std::string& path) {
    std::string p = path;
    // keep "C:\" whole: only strip when something else precedes the separator
    while (p.size() > 3 && (p.back() == '\\' || p.back() == '/')) p.pop_back();
    if (p.size() == 3 && p[1] == ':' && (p[2] == '/')) p[2] = '\\';
    return p;
}

}  // namespace

std::string placeName(const std::string& path) {
    const std::string base = platform::baseName(path);
    return base.empty() ? path : base;
}

void Tree::load(Node* folder) {
    std::vector<Entry> entries;
    std::string error;
    folder->error.clear();
    const bool ok = listFolder(folder->path, showAll_, &entries, &error);
    // Sub-folders that were read before stay as they are, so that a refresh keeps what is open below.
    std::vector<std::unique_ptr<Node>> old;
    old.swap(folder->children);
    folder->loaded = true;
    if (!ok) {
        folder->error = error.empty() ? std::string("The folder could not be read.") : error;
        return;
    }
    for (const Entry& e : entries) {
        std::unique_ptr<Node> n;
        if (e.isDir()) {
            for (std::unique_ptr<Node>& o : old)
                if (o && o->name == e.name) {
                    n = std::move(o);
                    break;
                }
        }
        if (!n) {
            n.reset(new Node());
            n->name = e.name;
            n->path = platform::join(folder->path, e.name);
            n->kind = e.kind;
        }
        n->size = e.size;
        n->modified = e.modified;
        n->parent = folder;
        folder->children.push_back(std::move(n));
    }
}

void Tree::setPlaces(const std::vector<std::string>& paths) {
    std::vector<std::unique_ptr<Node>> next;
    for (const std::string& raw : paths) {
        const std::string path = trimSeparator(platform::normalise(raw));
        if (path.empty()) continue;
        std::unique_ptr<Node> n;
        for (std::unique_ptr<Node>& o : places_)
            if (o && o->path == path) {
                n = std::move(o);
                break;
            }
        if (!n) {
            n.reset(new Node());
            n->path = path;
            n->name = placeName(path);
            n->isPlace = true;
            n->kind = Kind::Folder;
            open(n.get());
        }
        next.push_back(std::move(n));
    }
    places_.swap(next);
}

void Tree::setShowAll(bool showAll) {
    if (showAll == showAll_) return;
    showAll_ = showAll;
    for (std::unique_ptr<Node>& p : places_) reloadLoaded(p.get());
}

void Tree::reloadLoaded(Node* node) {
    if (!node->loaded) return;
    load(node);
    for (std::unique_ptr<Node>& c : node->children)
        if (c->isDir()) reloadLoaded(c.get());
}

void Tree::open(Node* folder) {
    if (folder == nullptr || !folder->isDir()) return;
    folder->opened = true;
    folder->userLoaded = true;
    if (!folder->loaded) load(folder);
}

void Tree::close(Node* folder) {
    if (folder != nullptr) folder->opened = false;
}

void Tree::toggle(Node* folder) {
    if (folder == nullptr) return;
    if (folder->opened) close(folder);
    else open(folder);
}

void Tree::refresh(Node* folder) {
    if (folder == nullptr || !folder->isDir()) return;
    reloadLoaded(folder);
}

void Tree::refreshAll() {
    for (std::unique_ptr<Node>& p : places_) reloadLoaded(p.get());
}

int Tree::readBelow(Node* node, int budget) {
    int used = 0;
    if (!node->isDir() || !node->loaded) return 0;
    for (std::unique_ptr<Node>& c : node->children) {
        if (!c->isDir() || budget - used <= 0) continue;
        if (node->userLoaded && !c->loaded) {
            load(c.get());
            used++;
        }
        if (c->loaded && budget - used > 0) used += readBelow(c.get(), budget - used);
    }
    return used;
}

bool Tree::readBelowOpened(int maxReads) {
    int used = 0;
    for (std::unique_ptr<Node>& p : places_) used += readBelow(p.get(), maxReads - used);
    return used > 0;
}

void Tree::rows(const Node* node, int depth, std::vector<Row>* out) const {
    Row r;
    r.node = const_cast<Node*>(node);
    r.depth = depth;
    r.open = node->isDir() && node->opened;
    out->push_back(r);
    if (!r.open) return;
    Row note;
    note.node = r.node;
    note.depth = depth + 1;
    if (!node->error.empty()) {
        note.type = RowType::Error;
        out->push_back(note);
        return;
    }
    if (node->children.empty()) {
        note.type = RowType::Empty;
        out->push_back(note);
        return;
    }
    for (const std::unique_ptr<Node>& c : node->children) rows(c.get(), depth + 1, out);
}

bool Tree::filteredRows(Node* node, int depth, const std::string& filter, std::vector<Row>* out) const {
    if (!node->isDir()) {
        if (!nameMatches(node->name, filter)) return false;
        Row r;
        r.node = node;
        r.depth = depth;
        out->push_back(r);
        return true;
    }
    std::vector<Row> inner;
    for (const std::unique_ptr<Node>& c : node->children) filteredRows(c.get(), depth + 1, filter, &inner);
    const bool selfMatch = nameMatches(node->name, filter);
    if (inner.empty() && !selfMatch && !node->isPlace) return false;
    Row r;
    r.node = node;
    r.depth = depth;
    r.open = !inner.empty();
    r.byFilter = true;
    out->push_back(r);
    for (Row& i : inner) out->push_back(i);
    return true;
}

void Tree::buildRows(const std::string& filter, std::vector<Row>* out) const {
    out->clear();
    bool any = false;
    for (const char c : filter)
        if (c != ' ') any = true;
    for (const std::unique_ptr<Node>& p : places_) {
        if (!any) rows(p.get(), 0, out);
        else filteredRows(p.get(), 0, filter, out);
    }
}

}  // namespace edifon::app::browser
