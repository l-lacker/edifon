#include "platform/file.h"

#include "platform/error.h"
#include "platform/path.h"
#include "platform/win32_util.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <new>

namespace edifon::platform {

namespace {

void fail(std::string* error, const std::string& what, unsigned long code) {
    if (error) *error = what + ": " + systemErrorText(code);
}
void failText(std::string* error, const std::string& text) {
    if (error) *error = text;
}

// A 32-bit program cannot hold more than this in one vector anyway.
constexpr std::uint64_t kAddressLimit = 0x7FFFFFFFull;
constexpr DWORD kChunk = 1u << 20;

class Handle {
public:
    explicit Handle(HANDLE h) : h_(h) {}
    ~Handle() { if (valid()) CloseHandle(h_); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    bool valid() const { return h_ != INVALID_HANDLE_VALUE && h_ != nullptr; }
    HANDLE get() const { return h_; }
    void close() { if (valid()) CloseHandle(h_); h_ = INVALID_HANDLE_VALUE; }
    void reset(HANDLE h) { close(); h_ = h; }
private:
    HANDLE h_;
};

std::int64_t toUnixMs(const FILETIME& ft) {
    const std::uint64_t t = ((std::uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    const std::uint64_t epoch = 116444736000000000ull;  // 1601 to 1970 in 100 ns units
    return t < epoch ? 0 : (std::int64_t)((t - epoch) / 10000);
}

bool attributes(const std::string& path, WIN32_FILE_ATTRIBUTE_DATA* data) {
    return GetFileAttributesExW(toWidePath(path).c_str(), GetFileExInfoStandard, data) != 0;
}

}  // namespace

bool readFile(const std::string& path, std::vector<std::uint8_t>* out, std::string* error, std::uint64_t maxBytes) {
    if (!out) {
        failText(error, "no output buffer");
        return false;
    }
    out->clear();
    Handle h(CreateFileW(toWidePath(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!h.valid()) {
        fail(error, "cannot open " + path, GetLastError());
        return false;
    }
    // A device or a pipe has no size to trust.
    if (GetFileType(h.get()) != FILE_TYPE_DISK) {
        failText(error, path + " is not a regular file");
        return false;
    }
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h.get(), &size) || size.QuadPart < 0) {
        fail(error, "cannot get the size of " + path, GetLastError());
        return false;
    }
    const std::uint64_t bytes = (std::uint64_t)size.QuadPart;
    if (bytes > maxBytes || bytes > kAddressLimit) {
        char limit[64];
        std::snprintf(limit, sizeof limit, "%llu", (unsigned long long)(maxBytes < kAddressLimit ? maxBytes : kAddressLimit));
        failText(error, path + " is larger than the limit of " + limit + " bytes");
        return false;
    }
    try {
        out->resize((size_t)bytes);
    } catch (const std::bad_alloc&) {
        out->clear();
        failText(error, "not enough memory to read " + path);
        return false;
    }
    size_t done = 0;
    while (done < (size_t)bytes) {
        const size_t left = (size_t)bytes - done;
        DWORD want = left < kChunk ? (DWORD)left : kChunk;
        DWORD got = 0;
        if (!ReadFile(h.get(), out->data() + done, want, &got, nullptr)) {
            fail(error, "cannot read " + path, GetLastError());
            out->clear();
            return false;
        }
        if (got == 0) break;
        done += got;
    }
    if (done != (size_t)bytes) {
        failText(error, path + " changed while it was being read");
        out->clear();
        return false;
    }
    return true;
}

bool writeFileAtomic(const std::string& path, const void* data, std::size_t size, std::string* error) {
    if (size != 0 && !data) {
        failText(error, "no data to write");
        return false;
    }
    // The name is new for this process; a file of that name can only be left over from an earlier process with the
    // same id that died half way, so another name is tried.
    static std::atomic<unsigned> counter(0);
    std::wstring wtmp;
    Handle h(INVALID_HANDLE_VALUE);
    DWORD createError = 0;
    for (int attempt = 0; attempt < 64 && !h.valid(); attempt++) {
        char suffix[64];
        std::snprintf(suffix, sizeof suffix, ".edifon-%lu-%u.tmp", (unsigned long)GetCurrentProcessId(), counter.fetch_add(1));
        wtmp = toWidePath(path + suffix);
        h.reset(CreateFileW(wtmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        createError = h.valid() ? 0 : GetLastError();
        if (createError != ERROR_FILE_EXISTS && createError != ERROR_ALREADY_EXISTS) break;
    }
    if (!h.valid()) {
        fail(error, "cannot create a temporary file for " + path, createError);
        return false;
    }
    const unsigned char* p = (const unsigned char*)data;
    size_t left = size;
    while (left > 0) {
        const DWORD want = left < kChunk ? (DWORD)left : kChunk;
        DWORD wrote = 0;
        if (!WriteFile(h.get(), p, want, &wrote, nullptr) || wrote == 0) {
            const DWORD code = GetLastError();
            h.close();
            DeleteFileW(wtmp.c_str());
            fail(error, "cannot write " + path, code);
            return false;
        }
        p += wrote;
        left -= wrote;
    }
    if (!FlushFileBuffers(h.get())) {
        const DWORD code = GetLastError();
        h.close();
        DeleteFileW(wtmp.c_str());
        fail(error, "cannot flush " + path, code);
        return false;
    }
    h.close();

    // A virus scanner or an indexer may hold the target for a moment.
    DWORD code = 0;
    for (int attempt = 0; attempt < 5; attempt++) {
        if (MoveFileExW(wtmp.c_str(), toWidePath(path).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        code = GetLastError();
        if (code != ERROR_SHARING_VIOLATION && code != ERROR_ACCESS_DENIED && code != ERROR_LOCK_VIOLATION) break;
        Sleep(40);
    }
    DeleteFileW(wtmp.c_str());
    fail(error, "cannot replace " + path, code);
    return false;
}

bool fileExists(const std::string& path) {
    const DWORD a = GetFileAttributesW(toWidePath(path).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool dirExists(const std::string& path) {
    const DWORD a = GetFileAttributesW(toWidePath(path).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool fileSize(const std::string& path, std::uint64_t* size) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!attributes(path, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return false;
    if (size) *size = ((std::uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
    return true;
}

bool modifiedTime(const std::string& path, std::int64_t* unixMs) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!attributes(path, &d)) return false;
    if (unixMs) *unixMs = toUnixMs(d.ftLastWriteTime);
    return true;
}

bool makeDirs(const std::string& path, std::string* error) {
    if (path.empty()) {
        failText(error, "empty folder name");
        return false;
    }
    if (dirExists(path)) return true;
    const std::string parent = dirName(path);
    // A root that does not exist (a missing drive) ends the recursion here.
    if (parent != path && !parent.empty() && !makeDirs(parent, error)) return false;
    if (CreateDirectoryW(toWidePath(path).c_str(), nullptr)) return true;
    const DWORD code = GetLastError();
    if (code == ERROR_ALREADY_EXISTS && dirExists(path)) return true;
    fail(error, "cannot create folder " + path, code);
    return false;
}

bool removeFile(const std::string& path, std::string* error) {
    const std::wstring w = toWidePath(path);
    if (DeleteFileW(w.c_str())) return true;
    DWORD code = GetLastError();
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return true;
    if (code == ERROR_ACCESS_DENIED) {
        const DWORD a = GetFileAttributesW(w.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY) && !(a & FILE_ATTRIBUTE_DIRECTORY)) {
            SetFileAttributesW(w.c_str(), a & ~(DWORD)FILE_ATTRIBUTE_READONLY);
            if (DeleteFileW(w.c_str())) return true;
            code = GetLastError();
        }
    }
    fail(error, "cannot delete " + path, code);
    return false;
}

bool removeDir(const std::string& path, std::string* error) {
    if (RemoveDirectoryW(toWidePath(path).c_str())) return true;
    const DWORD code = GetLastError();
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return true;
    fail(error, "cannot remove folder " + path, code);
    return false;
}

bool renameFile(const std::string& from, const std::string& to, std::string* error) {
    if (MoveFileExW(toWidePath(from).c_str(), toWidePath(to).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) return true;
    fail(error, "cannot move " + from + " to " + to, GetLastError());
    return false;
}

bool listDir(const std::string& path, std::vector<DirEntry>* out, std::string* error) {
    return listDirBounded(path, out, 0, nullptr, nullptr, error);
}

bool listDirBounded(const std::string& path, std::vector<DirEntry>* out, std::size_t maxEntries, const std::atomic<bool>* cancel,
                    ListStop* stop, std::string* error) {
    if (stop != nullptr) *stop = ListStop();
    if (!out) {
        failText(error, "no output list");
        return false;
    }
    out->clear();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(toWidePath(join(path, "*")).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        // The root of a drive has no "." entry, so an empty one reports "not found".
        if (code == ERROR_FILE_NOT_FOUND && dirExists(path)) return true;
        fail(error, "cannot list " + path, code);
        return false;
    }
    do {
        const std::wstring_view name(fd.cFileName);
        if (name == L"." || name == L"..") continue;
        if (maxEntries != 0 && out->size() >= maxEntries) {
            if (stop != nullptr) stop->limited = true;
            FindClose(h);
            return true;
        }
        // asked every 256 entries: a folder of millions takes a while to walk even when nothing is kept
        if ((out->size() & 255) == 0 && cancel != nullptr && cancel->load()) {
            if (stop != nullptr) stop->cancelled = true;
            FindClose(h);
            return true;
        }
        DirEntry e;
        e.name = narrow(name);
        e.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        e.hidden = (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0;
        e.link = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
        e.size = e.isDir ? 0 : (((std::uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow);
        e.modified = toUnixMs(fd.ftLastWriteTime);
        out->push_back(std::move(e));
    } while (FindNextFileW(h, &fd));
    const DWORD last = GetLastError();
    FindClose(h);
    if (last != ERROR_NO_MORE_FILES) {
        fail(error, "cannot list " + path, last);
        return false;
    }
    return true;
}

}  // namespace edifon::platform
