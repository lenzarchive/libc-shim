#include "no-fortify.h"
#include "statvfs.h"

using namespace shim;

#ifdef _WIN32
#include <windows.h>
#include <cerrno>
int shim::statvfs(const char *path, struct vfs *buf) {
    wchar_t wide[MAX_PATH];
    wchar_t root[MAX_PATH];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, MAX_PATH)) {
        errno = EINVAL;
        return -1;
    }
    if (!GetVolumePathNameW(wide, root, MAX_PATH)) {
        errno = ENOENT;
        return -1;
    }
    DWORD spc = 0, bps = 0, freec = 0, totc = 0;
    ULARGE_INTEGER avail, total, freeb;
    if (!GetDiskFreeSpaceW(root, &spc, &bps, &freec, &totc) || !GetDiskFreeSpaceExW(root, &avail, &total, &freeb)) {
        errno = ENOENT;
        return -1;
    }
    uint64_t bs = (uint64_t) spc * bps;
    if (!bs)
        bs = 4096;
    buf->f_bsize = bs;
    buf->f_frsize = bs;
    buf->f_blocks = total.QuadPart / bs;
    buf->f_bfree = freeb.QuadPart / bs;
    buf->f_bavail = avail.QuadPart / bs;
    buf->f_files = 0;
    buf->f_ffree = 0;
    buf->f_favail = 0;
    buf->f_fsid = 0;
    buf->f_flag = 0;
    buf->f_namemax = 255;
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
#endif

void shim::add_statvfs_shimmed_symbols(std::vector<shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"statvfs", statvfs}
    });
}
