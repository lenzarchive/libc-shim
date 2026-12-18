#pragma once
#include <winsock2.h>
#include <errno.h>
struct ifaddrs {
    struct ifaddrs* ifa_next;
    char* ifa_name;
    unsigned ifa_flags;
    struct sockaddr* ifa_addr;
    struct sockaddr* ifa_netmask;
    struct sockaddr* ifa_broadaddr;
    void* ifa_data;
};
static inline int getifaddrs(struct ifaddrs** p) { errno = ENOSYS; return -1; }
static inline void freeifaddrs(struct ifaddrs* p) {}
