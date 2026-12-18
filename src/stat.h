#pragma once

#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <libc_shim.h>

namespace shim {

    namespace bionic {

        struct bionic_timespec { int64_t tv_sec; int64_t tv_nsec; };

#ifdef __x86_64__
        struct stat {
            uint64_t st_dev;
            uint64_t st_ino;
            uint64_t st_nlink;
            unsigned int st_mode;
            unsigned int st_uid;
            unsigned int st_gid;
            unsigned int __pad0;
            uint64_t st_rdev;
            int64_t st_size;
            int64_t st_blksize;
            int64_t st_blocks;
            bionic_timespec st_atim;
            bionic_timespec st_mtim;
            bionic_timespec st_ctim;
            int64_t __pad3[3];
        };
#elif defined(__aarch64__)
        struct stat {
            uint64_t st_dev;
            uint64_t st_ino;
            unsigned int st_mode;
            unsigned int st_nlink;
            unsigned int st_uid;
            unsigned int st_gid;
            uint64_t st_rdev;
            uint64_t __pad0;
            int64_t st_size;
            int st_blksize;
            int __pad1;
            int64_t st_blocks;
            bionic_timespec st_atim;
            bionic_timespec st_mtim;
            bionic_timespec st_ctim;
            unsigned int __pad2;
	    unsigned int __pad3;
        };
#else
        struct stat {
            unsigned long long st_dev;
            unsigned char __pad0[4];
            unsigned long __st_ino;
            unsigned int st_mode;
            unsigned int st_nlink;
            unsigned int st_uid;
            unsigned int st_gid;
            unsigned long long st_rdev;
            unsigned char __pad3[4];
            long long st_size;
            unsigned long st_blksize;
            unsigned long long st_blocks;
            timespec st_atim;
            timespec st_mtim;
            timespec st_ctim;
            unsigned long long st_ino;
        };
#endif

#if defined(__APPLE__) || defined(__FreeBSD__)
        void from_host(struct ::stat const &info, stat &result);
#else
        void from_host(struct ::stat64 const &info, stat &result);
#endif

    }

    int utimensat(int dirfd, const char *pathname, const struct timespec times[2], int flags);

    int stat(const char *path, bionic::stat *s);
    int fstat(int fd, bionic::stat *s);
    int lstat(const char *path,bionic::stat *s);

    void add_stat_shimmed_symbols(std::vector<shimmed_symbol> &list);

}
