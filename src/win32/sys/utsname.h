#pragma once
#include <string.h>
struct utsname { char sysname[65], nodename[65], release[65], version[65], machine[65]; };
static inline int uname(struct utsname* u) {
    memset(u, 0, sizeof(*u));
    strcpy(u->sysname, "Windows");
    strcpy(u->nodename, "localhost");
    strcpy(u->release, "10");
    strcpy(u->version, "1");
    strcpy(u->machine, "x86_64");
    return 0;
}
