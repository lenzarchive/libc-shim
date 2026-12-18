#pragma once
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <malloc.h>
#include <time.h>
#include <pthread.h>
#ifndef CLOCK_BOOTTIME
#define CLOCK_BOOTTIME CLOCK_MONOTONIC
#endif
static inline int posix_memalign(void** out, size_t al, size_t sz) {
    if (al > 16) return ENOMEM;
    void* p = malloc(sz ? sz : 1);
    if (!p) return ENOMEM;
    *out = p;
    return 0;
}
static inline void* valloc(size_t sz) { errno = ENOMEM; return NULL; }
static inline size_t malloc_usable_size(void* p) { return _msize(p); }
static inline char* realpath(const char* p, char* r) { return _fullpath(r, p, r ? 4096 : 0); }
static inline unsigned long long strtoul_l(const char* s, char** e, int b, void* l) { return strtoull(s, e, b); }
static inline unsigned long long strtoull_l(const char* s, char** e, int b, void* l) { return strtoull(s, e, b); }
static inline long long strtoll_l(const char* s, char** e, int b, void* l) { return strtoll(s, e, b); }
static inline float strtof_l(const char* s, char** e, void* l) { return strtof(s, e); }
static inline long double strtold_l(const char* s, char** e, void* l) { return strtold(s, e); }
static inline long long strtoq(const char* s, char** e, int b) { return strtoll(s, e, b); }
static inline unsigned long long strtouq(const char* s, char** e, int b) { return strtoull(s, e, b); }
static inline int setenv(const char* n, const char* v, int o) {
    if (!o && getenv(n)) return 0;
    return _putenv_s(n, v) == 0 ? 0 : -1;
}
static inline int unsetenv(const char* n) {
    char b[512];
    snprintf(b, sizeof(b), "%s=", n);
    return _putenv(b);
}
static inline int setpriority(int w, int who, int p) { errno = ENOSYS; return -1; }
static inline int rand_r(unsigned int* s) { *s = *s * 1103515245u + 12345u; return (int)((*s >> 16) & 0x7fff); }
static inline int64_t random(void) { return ((int64_t)rand() << 16) ^ rand(); }
static inline void srandom(unsigned int s) { srand(s); }
static inline char* initstate(unsigned int s, char* st, size_t n) { return NULL; }
static inline char* setstate(char* st) { return NULL; }
static uint64_t __x48 = 0x1234ABCD330EULL;
static inline uint64_t __step48(uint64_t x) { return (x * 0x5DEECE66DULL + 0xB) & 0xFFFFFFFFFFFFULL; }
static inline uint64_t __load48(const unsigned short* x) { return (uint64_t)x[0] | ((uint64_t)x[1] << 16) | ((uint64_t)x[2] << 32); }
static inline void __store48(unsigned short* x, uint64_t v) { x[0] = (unsigned short)v; x[1] = (unsigned short)(v >> 16); x[2] = (unsigned short)(v >> 32); }
static inline double erand48(unsigned short x[3]) { uint64_t v = __step48(__load48(x)); __store48(x, v); return (double)v / 281474976710656.0; }
static inline int64_t nrand48(unsigned short x[3]) { uint64_t v = __step48(__load48(x)); __store48(x, v); return (int64_t)(v >> 17); }
static inline int64_t jrand48(unsigned short x[3]) { uint64_t v = __step48(__load48(x)); __store48(x, v); return (int64_t)(int32_t)(v >> 16); }
static inline double drand48(void) { __x48 = __step48(__x48); return (double)__x48 / 281474976710656.0; }
static inline int64_t lrand48(void) { __x48 = __step48(__x48); return (int64_t)(__x48 >> 17); }
static inline int64_t mrand48(void) { __x48 = __step48(__x48); return (int64_t)(int32_t)(__x48 >> 16); }
static inline void srand48(int64_t s) { __x48 = (((uint64_t)s & 0xFFFFFFFFULL) << 16) | 0x330E; }
static inline unsigned short* seed48(unsigned short s[3]) {
    static unsigned short old[3];
    __store48(old, __x48);
    __x48 = __load48(s);
    return old;
}
static inline void lcong48(unsigned short p[7]) { __x48 = __load48(p); }
