#include "no-fortify.h"
#include "statvfs.h"

using namespace shim;

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <cerrno>
#include <string>
#include "win32/fdops.h"
namespace {
struct space {
    uint64_t bs, blocks, bfree, bavail;
};

int volume_space(const wchar_t *wide, space &s) {
    wchar_t root[MAX_PATH];
    if (!GetVolumePathNameW(wide, root, MAX_PATH))
        return ENOENT;
    DWORD spc = 0, bps = 0, freec = 0, totc = 0;
    ULARGE_INTEGER avail, total, freeb;
    if (!GetDiskFreeSpaceW(root, &spc, &bps, &freec, &totc) || !GetDiskFreeSpaceExW(root, &avail, &total, &freeb))
        return ENOENT;
    uint64_t bs = (uint64_t) spc * bps;
    if (!bs)
        bs = 4096;
    s.bs = bs;
    s.blocks = total.QuadPart / bs;
    s.bfree = freeb.QuadPart / bs;
    s.bavail = avail.QuadPart / bs;
    return 0;
}
}

int shim::statvfs(const char *path, struct vfs *buf) {
    wchar_t wide[MAX_PATH];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, MAX_PATH)) {
        errno = EINVAL;
        return -1;
    }
    space s;
    if (int e = volume_space(wide, s)) {
        errno = e;
        return -1;
    }
    buf->f_bsize = s.bs;
    buf->f_frsize = s.bs;
    buf->f_blocks = s.blocks;
    buf->f_bfree = s.bfree;
    buf->f_bavail = s.bavail;
    buf->f_files = 0;
    buf->f_ffree = 0;
    buf->f_favail = 0;
    buf->f_fsid = 0;
    buf->f_flag = 0;
    buf->f_namemax = 255;
    return 0;
}

int shim::fstatfs(int fd, struct fsstat *buf) {
    if (winfd::is_dir_fd(fd)) {
        std::wstring path;
        if (!winfd::dir_path(fd, path))
            return -1;
        space s;
        if (int e = volume_space(path.c_str(), s)) {
            errno = e;
            return -1;
        }
        *buf = {};
        buf->f_bsize = s.bs;
        buf->f_frsize = s.bs;
        buf->f_blocks = s.blocks;
        buf->f_bfree = s.bfree;
        buf->f_bavail = s.bavail;
        buf->f_namelen = 255;
        return 0;
    }
    HANDLE h = (HANDLE) _get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) {
        errno = EBADF;
        return -1;
    }
    wchar_t wide[MAX_PATH];
    DWORD n = GetFinalPathNameByHandleW(h, wide, MAX_PATH, VOLUME_NAME_DOS);
    if (!n || n >= MAX_PATH) {
        errno = EBADF;
        return -1;
    }
    space s;
    if (int e = volume_space(wide, s)) {
        errno = e;
        return -1;
    }
    *buf = {};
    buf->f_bsize = s.bs;
    buf->f_frsize = s.bs;
    buf->f_blocks = s.blocks;
    buf->f_bfree = s.bfree;
    buf->f_bavail = s.bavail;
    buf->f_namelen = 255;
    return 0;
}
#else
int shim::statvfs(const char *path, struct vfs *buf) {
    struct ::statvfs tmp = {};
    int ret = ::statvfs(path, &tmp);
    buf->f_bsize = tmp.f_bsize;
    buf->f_frsize = tmp.f_frsize;
    buf->f_blocks = tmp.f_blocks;
    buf->f_bfree = tmp.f_bfree;
    buf->f_bavail = tmp.f_bavail;
    buf->f_files = tmp.f_files;
    buf->f_ffree = tmp.f_ffree;
    buf->f_favail = tmp.f_favail;
    buf->f_fsid = tmp.f_fsid;
    buf->f_flag = tmp.f_flag;
    buf->f_namemax = tmp.f_namemax;

    return ret;
}

int shim::fstatfs(int fd, struct fsstat *buf) {
    struct ::statvfs tmp = {};
    int ret = ::fstatvfs(fd, &tmp);
    if (ret != 0)
        return ret;
    *buf = {};
    buf->f_bsize = tmp.f_bsize;
    buf->f_frsize = tmp.f_frsize;
    buf->f_blocks = tmp.f_blocks;
    buf->f_bfree = tmp.f_bfree;
    buf->f_bavail = tmp.f_bavail;
    buf->f_files = tmp.f_files;
    buf->f_ffree = tmp.f_ffree;
    buf->f_namelen = tmp.f_namemax;
    buf->f_flags = tmp.f_flag;
    return 0;
}
#endif

void shim::add_statvfs_shimmed_symbols(std::vector<shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"statvfs", statvfs},
        {"fstatfs", fstatfs}
    });
}
