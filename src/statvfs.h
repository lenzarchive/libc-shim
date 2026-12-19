#pragma once

#include <stdint.h>
#include <sys/cdefs.h>
#include <sys/types.h>
#include <libc_shim.h>
#include <sys/statvfs.h>

namespace shim {
    struct vfs {
        /** Block size. */
        uint64_t f_bsize;
        /** Fragment size. */
        uint64_t f_frsize;
        /** Total size of filesystem in `f_frsize` blocks. */
        fsblkcnt_t f_blocks;
        /** Number of free blocks. */
        fsblkcnt_t f_bfree;
        /** Number of free blocks for non-root. */
        fsblkcnt_t f_bavail;
        /** Number of inodes. */
        fsfilcnt_t f_files;
        /** Number of free inodes. */
        fsfilcnt_t f_ffree;
        /** Number of free inodes for non-root. */
        fsfilcnt_t f_favail;
        /** Filesystem id. */
        uint64_t f_fsid;
        /** Mount flags. (See `ST_` constants.) */
        uint64_t f_flag;
        /** Maximum filename length. */
        uint64_t f_namemax;
#if defined(__LP64__)
        uint32_t __f_reserved[6];
#endif
    };
    int statvfs(const char *path, struct vfs * buf);

    struct fsstat {
        uint64_t f_type;
        uint64_t f_bsize;
        uint64_t f_blocks;
        uint64_t f_bfree;
        uint64_t f_bavail;
        uint64_t f_files;
        uint64_t f_ffree;
        int32_t f_fsid[2];
        uint64_t f_namelen;
        uint64_t f_frsize;
        uint64_t f_flags;
        uint64_t f_spare[4];
    };
    int fstatfs(int fd, struct fsstat * buf);

    void add_statvfs_shimmed_symbols(std::vector<shimmed_symbol> &list);
}




