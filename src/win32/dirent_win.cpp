#include <windows.h>
#include <errno.h>
#include <string.h>
#include <string>
#include "dirent.h"
struct win_DIR {
    HANDLE h;
    WIN32_FIND_DATAA fd;
    bool first;
    std::string pat;
    struct dirent ent;
};
extern "C" DIR* opendir(const char* p) {
    auto* d = new win_DIR;
    d->pat = std::string(p) + "\\*";
    d->h = FindFirstFileA(d->pat.c_str(), &d->fd);
    if (d->h == INVALID_HANDLE_VALUE) {
        delete d;
        errno = ENOENT;
        return nullptr;
    }
    d->first = true;
    return d;
}
extern "C" struct dirent* readdir(DIR* d) {
    if (!d->first && !FindNextFileA(d->h, &d->fd)) return nullptr;
    d->first = false;
    memset(&d->ent, 0, sizeof d->ent);
    strncpy(d->ent.d_name, d->fd.cFileName, sizeof d->ent.d_name - 1);
    d->ent.d_type = (d->fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? DT_DIR : DT_REG;
    return &d->ent;
}
extern "C" int closedir(DIR* d) {
    FindClose(d->h);
    delete d;
    return 0;
}
extern "C" void rewinddir(DIR* d) {
    FindClose(d->h);
    d->h = FindFirstFileA(d->pat.c_str(), &d->fd);
    d->first = true;
}
extern "C" DIR* fdopendir(int) { errno = ENOSYS; return nullptr; }
extern "C" long telldir(DIR*) { return 0; }
extern "C" void seekdir(DIR*, long) {}
extern "C" int dirfd(DIR*) { errno = ENOSYS; return -1; }
