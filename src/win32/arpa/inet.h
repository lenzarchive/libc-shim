#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdint.h>
static inline uint32_t inet_lnaof(struct in_addr a) { uint32_t h = ntohl(a.s_addr); return !(h >> 31) ? (h & 0xffffff) : ((h >> 30) == 2 ? (h & 0xffff) : (h & 0xff)); }
static inline uint32_t inet_netof(struct in_addr a) { uint32_t h = ntohl(a.s_addr); return !(h >> 31) ? (h >> 24) : ((h >> 30) == 2 ? (h >> 16) : (h >> 8)); }
static inline struct in_addr inet_makeaddr(uint32_t n, uint32_t h) {
    struct in_addr a;
    uint32_t v = n < 256 ? ((n << 24) | (h & 0xffffff)) : (n < 65536 ? ((n << 16) | (h & 0xffff)) : ((n << 8) | (h & 0xff)));
    a.s_addr = htonl(v);
    return a;
}
static inline uint32_t inet_network(const char* c) { uint32_t a = inet_addr(c); return a == 0xffffffffu ? a : ntohl(a); }
