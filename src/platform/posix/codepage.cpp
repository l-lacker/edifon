#include "platform/codepage.h"

#include <errno.h>
#include <iconv.h>

#include <cstdio>

namespace edifon::platform {

namespace {

// The name iconv knows a code page of Windows by.
std::string nameOf(unsigned codePage) {
    switch (codePage) {
        case 932: return "CP932";
        case 936: return "GBK";
        case 949: return "CP949";
        case 950: return "CP950";
        case 1200: return "UTF-16LE";
        case 1201: return "UTF-16BE";
        case 10000: return "MACINTOSH";
        case 20127: return "US-ASCII";
        case 20866: return "KOI8-R";
        case 20932: return "EUC-JP";
        case 21866: return "KOI8-U";
        case 50220:
        case 50221:
        case 50222: return "ISO-2022-JP";
        case 50225: return "ISO-2022-KR";
        case 51932: return "EUC-JP";
        case 51936: return "GB2312";
        case 51949: return "EUC-KR";
        case 52936: return "HZ-GB-2312";
        case 54936: return "GB18030";
        case 65000: return "UTF-7";
        case 65001: return "UTF-8";
    }
    if (codePage >= 28591 && codePage <= 28606) return "ISO-8859-" + std::to_string(codePage - 28590);
    return "CP" + std::to_string(codePage);
}

bool convert(const std::string& to, const std::string& from, const char* data, std::size_t size, std::string* out) {
    out->clear();
    iconv_t c = iconv_open(to.c_str(), from.c_str());
    if (c == (iconv_t)-1) return false;
    char* in = const_cast<char*>(data);
    std::size_t left = size;
    bool ok = true, flushing = false;
    for (;;) {
        char buf[1024];
        char* o = buf;
        std::size_t room = sizeof buf;
        // the last call, without input, ends a stateful encoding (ISO-2022-JP) in its first state
        const std::size_t r = flushing ? iconv(c, nullptr, nullptr, &o, &room) : iconv(c, &in, &left, &o, &room);
        out->append(buf, sizeof buf - room);
        if (r == (std::size_t)-1) {
            if (errno == E2BIG) continue;
            ok = false;  // not valid in that code page, or a character it has not
            break;
        }
        if (r > 0) {
            ok = false;  // something was replaced by a likeness
            break;
        }
        if (flushing) break;
        flushing = true;
    }
    iconv_close(c);
    if (!ok) out->clear();
    return ok;
}

}  // namespace

bool codePageToUtf8(unsigned codePage, const std::uint8_t* data, std::size_t size, std::string* utf8) {
    utf8->clear();
    if (size == 0) return true;
    return convert("UTF-8", nameOf(codePage), (const char*)data, size, utf8);
}

bool utf8ToCodePage(unsigned codePage, const std::string& utf8, std::vector<std::uint8_t>* out) {
    out->clear();
    if (utf8.empty()) return true;
    std::string bytes;
    if (!convert(nameOf(codePage), "UTF-8", utf8.data(), utf8.size(), &bytes)) return false;
    out->assign(bytes.begin(), bytes.end());
    return true;
}

}  // namespace edifon::platform
