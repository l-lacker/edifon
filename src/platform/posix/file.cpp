#include "platform/file.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include <new>

#include "platform/error.h"
#include "platform/path.h"

namespace edifon::platform {

namespace {

void fail(std::string* error, const std::string& what, int code) {
    if (error) *error = what + ": " + systemErrorText((unsigned long)code);
}
void failText(std::string* error, const std::string& text) {
    if (error) *error = text;
}

// Nothing the program reads comes near this; it is the limit of the 32-bit program of Windows.
constexpr std::uint64_t kAddressLimit = 0x7FFFFFFFull;
constexpr std::size_t kChunk = 1u << 20;

std::int64_t modifiedMs(const struct stat& st) {
#if defined(__APPLE__)
    return (std::int64_t)st.st_mtimespec.tv_sec * 1000 + st.st_mtimespec.tv_nsec / 1000000;
#else
    return (std::int64_t)st.st_mtim.tv_sec * 1000 + st.st_mtim.tv_nsec / 1000000;
#endif
}

class File {
public:
    explicit File(int fd) : fd_(fd) {}
    ~File() { close(); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    bool valid() const { return fd_ >= 0; }
    int get() const { return fd_; }
    int close() {
        const int r = fd_ >= 0 ? ::close(fd_) : 0;
        fd_ = -1;
        return r;
    }
    void reset(int fd) {
        close();
        fd_ = fd;
    }

private:
    int fd_;
};

// To the disk, not only to the system: after a power cut either the old or the new file is there.
bool flush(int fd) {
#if defined(__APPLE__)
    if (fcntl(fd, F_FULLFSYNC) == 0) return true;  // refused on network and foreign disks: the plain way then
#endif
    // a file system that cannot flush (some network and FUSE ones) says EINVAL or ENOSYS; the data is written
    return fsync(fd) == 0 || errno == EINVAL || errno == ENOSYS || errno == ENOTSUP;
}

}  // namespace

bool readFile(const std::string& path, std::vector<std::uint8_t>* out, std::string* error, std::uint64_t maxBytes) {
    if (!out) {
        failText(error, "no output buffer");
        return false;
    }
    out->clear();
    // without waiting: opening a pipe nobody writes to would not come back
    File f(open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
    if (!f.valid()) {
        fail(error, "cannot open " + path, errno);
        return false;
    }
    struct stat st;
    if (fstat(f.get(), &st) != 0) {
        fail(error, "cannot get the size of " + path, errno);
        return false;
    }
    if (!S_ISREG(st.st_mode)) {
        failText(error, path + " is not a regular file");
        return false;
    }
    const std::uint64_t bytes = (std::uint64_t)st.st_size;
    if (bytes > maxBytes || bytes > kAddressLimit) {
        failText(error, path + " is larger than the limit of " + std::to_string(maxBytes < kAddressLimit ? maxBytes : kAddressLimit) + " bytes");
        return false;
    }
    try {
        out->resize((std::size_t)bytes);
    } catch (const std::bad_alloc&) {
        out->clear();
        failText(error, "not enough memory to read " + path);
        return false;
    }
    std::size_t done = 0;
    while (done < (std::size_t)bytes) {
        const std::size_t left = (std::size_t)bytes - done;
        const ssize_t got = ::read(f.get(), out->data() + done, left < kChunk ? left : kChunk);
        if (got < 0) {
            if (errno == EINTR) continue;
            fail(error, "cannot read " + path, errno);
            out->clear();
            return false;
        }
        if (got == 0) break;
        done += (std::size_t)got;
    }
    if (done != (std::size_t)bytes) {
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
    // A link is followed: the file it names is replaced, and the link stays a link.
    std::string target = path;
    mode_t mode = 0;
    struct stat st;
    if (lstat(path.c_str(), &st) == 0 && S_ISLNK(st.st_mode)) {
        char* r = realpath(path.c_str(), nullptr);
        if (r != nullptr) {
            target = r;
            free(r);
        }
    }
    if (stat(target.c_str(), &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            fail(error, "cannot replace " + path, EISDIR);
            return false;
        }
        // rename() would replace a file the user may not write to: on Windows that is refused, and here as well
        if (S_ISREG(st.st_mode) && access(target.c_str(), W_OK) != 0) {
            fail(error, "cannot replace " + path, errno);
            return false;
        }
        mode = st.st_mode & 07777;
    }
    static std::atomic<unsigned> counter(0);
    std::string temp;
    File f(-1);
    int createError = 0;
    for (int attempt = 0; attempt < 64 && !f.valid(); attempt++) {
        temp = target + ".edifon-" + std::to_string((long)getpid()) + "-" + std::to_string(counter.fetch_add(1)) + ".tmp";
        f.reset(open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666));
        createError = f.valid() ? 0 : errno;
        if (createError != EEXIST) break;
    }
    if (!f.valid()) {
        fail(error, "cannot create a temporary file for " + path, createError);
        return false;
    }
    auto give = [&](const std::string& what, int code) {
        f.close();
        unlink(temp.c_str());
        fail(error, what + path, code);
        return false;
    };
    const unsigned char* p = (const unsigned char*)data;
    std::size_t left = size;
    while (left > 0) {
        const ssize_t wrote = ::write(f.get(), p, left < kChunk ? left : kChunk);
        if (wrote < 0 && errno == EINTR) continue;
        if (wrote <= 0) return give("cannot write ", wrote < 0 ? errno : EIO);
        p += wrote;
        left -= (std::size_t)wrote;
    }
    if (mode != 0 && fchmod(f.get(), mode) != 0) {
        // a disk without permissions (FAT, some shares): the file is written all the same
    }
    if (!flush(f.get())) return give("cannot flush ", errno);
    if (f.close() != 0) return give("cannot write ", errno);  // a full network disk says so only here
    if (rename(temp.c_str(), target.c_str()) != 0) return give("cannot replace ", errno);
    return true;
}

bool fileExists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 && !S_ISDIR(st.st_mode);
}

bool dirExists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool fileSize(const std::string& path, std::uint64_t* size) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || S_ISDIR(st.st_mode)) return false;
    if (size) *size = (std::uint64_t)st.st_size;
    return true;
}

bool modifiedTime(const std::string& path, std::int64_t* unixMs) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return false;
    if (unixMs) *unixMs = modifiedMs(st);
    return true;
}

bool makeDirs(const std::string& path, std::string* error) {
    if (path.empty()) {
        failText(error, "empty folder name");
        return false;
    }
    if (dirExists(path)) return true;
    const std::string parent = dirName(path);
    if (parent != path && !parent.empty() && !makeDirs(parent, error)) return false;
    if (mkdir(path.c_str(), 0777) == 0) return true;
    const int code = errno;
    if (code == EEXIST && dirExists(path)) return true;
    fail(error, "cannot create folder " + path, code);
    return false;
}

bool removeFile(const std::string& path, std::string* error) {
    if (unlink(path.c_str()) == 0 || errno == ENOENT || errno == ENOTDIR) return true;
    fail(error, "cannot delete " + path, errno);
    return false;
}

bool removeDir(const std::string& path, std::string* error) {
    if (rmdir(path.c_str()) == 0 || errno == ENOENT) return true;
    fail(error, "cannot remove folder " + path, errno);
    return false;
}

bool renameFile(const std::string& from, const std::string& to, std::string* error) {
    if (rename(from.c_str(), to.c_str()) == 0) return true;
    int code = errno;
    if (code == EXDEV && fileExists(from)) {
        // another disk: copied there whole, then taken away here
        std::vector<std::uint8_t> data;
        if (!readFile(from, &data, error, kAddressLimit) || !writeFileAtomic(to, data, error)) return false;
        return removeFile(from, error);
    }
    fail(error, "cannot move " + from + " to " + to, code);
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
    DIR* d = opendir(path.c_str());
    if (d == nullptr) {
        fail(error, "cannot list " + path, errno);
        return false;
    }
    int last = 0;
    for (;;) {
        errno = 0;
        const dirent* e = readdir(d);
        if (e == nullptr) {
            last = errno;
            break;
        }
        const std::string name = e->d_name;
        if (name == "." || name == "..") continue;
        if (maxEntries != 0 && out->size() >= maxEntries) {
            if (stop != nullptr) stop->limited = true;
            break;
        }
        // asked every 256 entries: a folder of millions takes a while to walk even when nothing is kept
        if ((out->size() & 255) == 0 && cancel != nullptr && cancel->load()) {
            if (stop != nullptr) stop->cancelled = true;
            break;
        }
        DirEntry entry;
        entry.name = name;
        entry.hidden = name[0] == '.';
        struct stat st;
        if (fstatat(dirfd(d), e->d_name, &st, AT_SYMLINK_NOFOLLOW) == 0) {
            entry.link = S_ISLNK(st.st_mode);
            // a link is shown as what it leads to; one that leads nowhere stays a file of no size
            if (entry.link && fstatat(dirfd(d), e->d_name, &st, 0) != 0) st.st_size = 0;
            entry.isDir = S_ISDIR(st.st_mode);
            entry.size = entry.isDir ? 0 : (std::uint64_t)st.st_size;
            entry.modified = modifiedMs(st);
        }
        out->push_back(std::move(entry));
    }
    closedir(d);
    if (last != 0) {
        fail(error, "cannot list " + path, last);
        return false;
    }
    return true;
}

}  // namespace edifon::platform
