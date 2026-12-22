#include "app/windows/browser/browser_files.h"

#include "core/foreign/foreign.h"

#include <algorithm>
#include <cstdio>

#include "platform/file.h"
#include "platform/path.h"

namespace edifon::app::browser {
namespace {

bool isDigit(unsigned char c) {
    return c >= '0' && c <= '9';
}

// Lower case for the letters a file name is likely to hold: ASCII and the Cyrillic block (two-byte sequences).
// Anything else is compared by its bytes. Returns the code unit to compare and how many bytes it used.
unsigned foldAt(const std::string& s, std::size_t i, std::size_t* used) {
    const unsigned char c = (unsigned char)s[i];
    *used = 1;
    if (c >= 'A' && c <= 'Z') return (unsigned)(c + 32);
    if ((c == 0xD0 || c == 0xD1) && i + 1 < s.size()) {
        const unsigned char d = (unsigned char)s[i + 1];
        if ((d & 0xC0) == 0x80) {
            unsigned cp = ((unsigned)(c & 0x1F) << 6) | (unsigned)(d & 0x3F);
            *used = 2;
            if (cp >= 0x410 && cp <= 0x42F) cp += 0x20;       // А-Я to а-я
            else if (cp >= 0x400 && cp <= 0x40F) cp += 0x50;  // Ѐ-Џ to ѐ-џ
            return 0x10000u + cp;  // above every single byte, so letters sort after ASCII
        }
    }
    return c;
}

std::string foldAll(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        std::size_t used = 1;
        const unsigned u = foldAt(s, i, &used);
        if (u >= 0x10000u) {
            const unsigned cp = u - 0x10000u;
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)u);
        }
        i += used;
    }
    return out;
}

}  // namespace

Kind classify(const std::string& name, bool isDir) {
    if (isDir) return Kind::Folder;
    const std::string ext = platform::extension(name);
    if (ext == ".mmf") return Kind::Ringtone;
    if (ext == ".mid" || ext == ".midi" || ext == ".rmi" || ext == ".kar") return Kind::Midi;
    if (core::foreignKindOfExtension(ext) != core::ForeignKind::None) return Kind::OtherTune;
    if (ext == ".edifon") return Kind::Project;
    if (ext == ".wav" || ext == ".aif" || ext == ".aiff") return Kind::Sound;
    if (ext == ".vma" || ext == ".vm3" || ext == ".vm5") return Kind::Voice;
    if (ext == ".spf") return Kind::Phrase;
    if (foreignKindName(name)[0] != 0) return Kind::Foreign;
    return Kind::Other;
}

const char* foreignKindName(const std::string& name) {
    const std::string ext = platform::extension(name);
    if (ext == ".mfm") return "MFM (Faith)";
    if (ext == ".dxm") return "Feelsound (DDI Pocket)";
    if (ext == ".als") return "P-Melody (DDI Pocket)";
    if (ext == ".cmd") return "Cyara melody";
    if (ext == ".mel" || ext == ".sml" || ext == ".mmd") return "dot-i Super-Chakumero";
    if (ext == ".smd" || ext == ".smz") return "J-SKY melody";
    return "";
}

bool isSystemName(const std::string& name) {
    static const char* const names[] = {"desktop.ini", "thumbs.db", "$recycle.bin", "system volume information", "pagefile.sys",
                                        "hiberfil.sys", "swapfile.sys", "recycler"};
    const std::string lower = foldAll(name);
    for (const char* n : names)
        if (lower == n) return true;
    return false;
}

int naturalCompare(const std::string& a, const std::string& b) {
    std::size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (isDigit((unsigned char)a[i]) && isDigit((unsigned char)b[j])) {
            // skip leading zeros, then the longer run is the larger number; equal lengths compare digit by digit
            std::size_t ie = i, je = j;
            while (ie < a.size() && isDigit((unsigned char)a[ie])) ie++;
            while (je < b.size() && isDigit((unsigned char)b[je])) je++;
            std::size_t is = i, js = j;
            while (is + 1 < ie && a[is] == '0') is++;
            while (js + 1 < je && b[js] == '0') js++;
            const std::size_t la = ie - is, lb = je - js;
            if (la != lb) return la < lb ? -1 : 1;
            const int c = a.compare(is, la, b, js, lb);
            if (c != 0) return c < 0 ? -1 : 1;
            i = ie;
            j = je;
            continue;
        }
        std::size_t ua = 1, ub = 1;
        const unsigned ca = foldAt(a, i, &ua), cb = foldAt(b, j, &ub);
        if (ca != cb) return ca < cb ? -1 : 1;
        i += ua;
        j += ub;
    }
    if (i < a.size()) return 1;
    if (j < b.size()) return -1;
    const int c = a.compare(b);
    return c < 0 ? -1 : (c > 0 ? 1 : 0);
}

void sortEntries(std::vector<Entry>* entries) {
    std::stable_sort(entries->begin(), entries->end(), [](const Entry& x, const Entry& y) {
        if (x.isDir() != y.isDir()) return x.isDir();
        return naturalCompare(x.name, y.name) < 0;
    });
}

bool listFolder(const std::string& path, bool showAll, std::vector<Entry>* out, std::string* error) {
    out->clear();
    std::vector<platform::DirEntry> raw;
    if (!platform::listDir(path, &raw, error)) return false;
    for (const platform::DirEntry& r : raw) {
        if (r.hidden || r.name.empty() || isSystemName(r.name)) continue;
        Entry e;
        e.kind = classify(r.name, r.isDir);
        if (e.kind == Kind::Other && !showAll) continue;
        e.name = r.name;
        e.size = r.isDir ? 0 : r.size;
        e.modified = r.modified;
        out->push_back(std::move(e));
    }
    sortEntries(out);
    return true;
}

bool nameMatches(const std::string& name, const std::string& query) {
    const std::string hay = foldAll(name);
    const std::string q = foldAll(query);
    std::size_t i = 0;
    while (i < q.size()) {
        while (i < q.size() && q[i] == ' ') i++;
        std::size_t e = i;
        while (e < q.size() && q[e] != ' ') e++;
        if (e > i && hay.find(q.substr(i, e - i)) == std::string::npos) return false;
        i = e;
    }
    return true;
}

std::string formatSize(std::uint64_t bytes) {
    char buf[32];
    if (bytes < 1024) {
        std::snprintf(buf, sizeof buf, "%u B", (unsigned)bytes);
        return buf;
    }
    static const char* const units[] = {"KB", "MB", "GB", "TB"};
    double v = (double)bytes / 1024.0;
    int u = 0;
    while (v >= 1000.0 && u < 3) {
        v /= 1024.0;
        u++;
    }
    if (v < 9.95) std::snprintf(buf, sizeof buf, "%.1f %s", v, units[u]);
    else std::snprintf(buf, sizeof buf, "%.0f %s", v, units[u]);
    return buf;
}

std::string formatDate(int year, int month, int day, int hour, int minute) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d", year, month, day, hour, minute);
    return buf;
}

}  // namespace edifon::app::browser
