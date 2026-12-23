#pragma once
#include <stddef.h>
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
struct dirent {
    unsigned long long d_ino;
    long long d_off;
    unsigned short d_reclen;
    unsigned char d_type;
    char d_name[260];
};
typedef struct win_DIR DIR;
#define DT_UNKNOWN 0
#define DT_DIR 4
#define DT_REG 8
#define opendir shim_win_opendir
#define readdir shim_win_readdir
#define closedir shim_win_closedir
#define rewinddir shim_win_rewinddir
#define telldir shim_win_telldir
#define seekdir shim_win_seekdir
DIR* opendir(const char* path);
struct dirent* readdir(DIR* d);
int closedir(DIR* d);
void rewinddir(DIR* d);
#ifdef __cplusplus
}
#endif
#ifdef __cplusplus
extern "C" {
#endif
DIR* fdopendir(int fd);
long telldir(DIR* d);
void seekdir(DIR* d, long pos);
int dirfd(DIR* d);
#ifdef __cplusplus
}
#endif
