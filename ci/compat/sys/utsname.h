#pragma once

#include <cstdio>
#include <cstring>

struct utsname {
    char sysname[65];
    char nodename[65];
    char release[65];
    char version[65];
    char machine[65];
};

static inline int uname(struct utsname *u) {
    std::memset(u, 0, sizeof(*u));
    std::strcpy(u->sysname, "Windows");
    std::strcpy(u->machine, "x86_64");
    return 0;
}
