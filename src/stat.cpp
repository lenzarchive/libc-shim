#include "no-fortify.h"
#include "stat.h"
#include "iorewrite.h"
#include "argrewrite.h"
#include "errno.h"
#ifdef _WIN32
#include "win32/fdops.h"
#endif

using namespace shim;

#if !defined(__APPLE__) && !defined(__FreeBSD__)

void bionic::from_host(struct ::stat64 const &info, stat &result) {
    result.st_dev = info.st_dev;
#ifndef __LP64__
    result.__st_ino = info.__st_ino;
#endif
    result.st_mode = info.st_mode;
    result.st_nlink = info.st_nlink;
    result.st_uid = info.st_uid;
    result.st_gid = info.st_gid;
    result.st_rdev = info.st_rdev;
    result.st_size = info.st_size;
#ifdef _WIN32
    result.st_blksize = 4096;
    result.st_blocks = (unsigned long long) ((info.st_size + 511) / 512);
    result.st_atim = {(int64_t) info.st_atime, 0};
    result.st_mtim = {(int64_t) info.st_mtime, 0};
    result.st_ctim = {(int64_t) info.st_ctime, 0};
#else
    result.st_blksize = (uint64_t) info.st_blksize;
    result.st_blocks = (unsigned long long) info.st_blocks;
    result.st_atim = info.st_atim;
    result.st_mtim = info.st_mtim;
    result.st_ctim = info.st_ctim;
#endif
    result.st_ino = info.st_ino;
}

int shim::stat(const char *path, bionic::stat *s) {
    struct ::stat64 tmp = {};
    int ret = ::stat64(path, &tmp);
    bionic::from_host(tmp, *s);
    return ret;
}

int shim::fstat(int fd, shim::bionic::stat *s) {
#ifdef _WIN32
    if (winfd::is_dir_fd(fd))
        return winfd::fstat_dir(fd, s);
#endif
    struct ::stat64 tmp = {};
    int ret = ::fstat64(fd, &tmp);
    bionic::from_host(tmp, *s);
    return ret;
}

int shim::lstat(const char *path, bionic::stat *s) {
    struct ::stat64 tmp = {};
    int ret = ::lstat64(path, &tmp);
    bionic::from_host(tmp, *s);
    return ret;
}

#else

void bionic::from_host(struct ::stat const &info, stat &result) {
    result.st_dev = info.st_dev;
#ifndef __LP64__
    result.__st_ino = info.st_ino;
#endif
    result.st_mode = info.st_mode;
    result.st_nlink = info.st_nlink;
    result.st_uid = info.st_uid;
    result.st_gid = info.st_gid;
    result.st_rdev = info.st_rdev;
    result.st_size = info.st_size;
    result.st_blksize = (uint64_t) info.st_blksize;
    result.st_blocks = (unsigned long long) info.st_blocks;
    result.st_atim = info.st_atimespec;
    result.st_mtim = info.st_mtimespec;
    result.st_ctim = info.st_ctimespec;
    result.st_ino = info.st_ino;
}

int shim::stat(const char *path, bionic::stat *s) {
    struct ::stat tmp = {};
    int ret = ::stat(path, &tmp);
    bionic::from_host(tmp, *s);
    return ret;
}

int shim::fstat(int fd, shim::bionic::stat *s) {
    struct ::stat tmp = {};
    int ret = ::fstat(fd, &tmp);
    bionic::from_host(tmp, *s);
    return ret;
}

int shim::lstat(const char *path, bionic::stat *s) {
    struct ::stat tmp = {};
    int ret = ::lstat(path, &tmp);
    bionic::from_host(tmp, *s);
    return ret;
}

#endif

int shim::utimensat(int dirfd, const char *pathname, const struct timespec times[2], int flags) {
#ifdef __APPLE__
    if(!utimensat) {
        return 0; // utimensat not available on macOS 10.12 or lower
    }
#endif
    return ::utimensat(dirfd, pathname, times, flags);
}

void shim::add_stat_shimmed_symbols(std::vector<shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"stat", WithErrnoUpdate(IOREWRITE1(stat))},
        {"fstat", WithErrnoUpdate(fstat)},
        {"stat64", WithErrnoUpdate(IOREWRITE1(stat))},
        {"fstat64", WithErrnoUpdate(fstat)},
        {"chmod", WithErrnoUpdate(IOREWRITE1(::chmod))},
        {"fchmod", WithErrnoUpdate(::fchmod)},
        {"fchmodat", WithErrnoUpdate(::fchmodat)},
        {"umask", WithErrnoUpdate(::umask)},
        {"mkdir", WithErrnoUpdate(IOREWRITE1(::mkdir))},
        {"utimensat", WithErrnoUpdate(utimensat)},
        {"lstat", WithErrnoUpdate(IOREWRITE1(lstat))},
    });
}
