#pragma once
struct statvfs { unsigned long f_bsize, f_frsize; unsigned long long f_blocks, f_bfree, f_bavail, f_files, f_ffree, f_favail; unsigned long f_fsid, f_flag, f_namemax; };
static inline int statvfs(const char* p, struct statvfs* s) { return -1; }
static inline int fstatvfs(int f, struct statvfs* s) { return -1; }
