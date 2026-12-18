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
#include <io.h>
#include <fcntl.h>
#include <ctype.h>
#include <sys/types.h>
static inline int link(const char* a, const char* b) { errno = ENOSYS; return -1; }
static inline pid_t fork(void) { errno = ENOSYS; return -1; }
static inline pid_t vfork(void) { errno = ENOSYS; return -1; }
static inline unsigned int getuid(void) { return 1000; }
static inline unsigned int geteuid(void) { return 1000; }
static inline unsigned int getgid(void) { return 1000; }
static inline unsigned int getegid(void) { return 1000; }
static inline pid_t getppid(void) { return 0; }
static inline pid_t getpgrp(void) { return (pid_t)_getpid(); }
static inline int nice(int n) { return 0; }
static inline int fchdir(int fd) { errno = ENOSYS; return -1; }
static inline int chown(const char* p, unsigned int u, unsigned int g) { errno = ENOSYS; return -1; }
static inline int lchown(const char* p, unsigned int u, unsigned int g) { errno = ENOSYS; return -1; }
static inline int fchown(int fd, unsigned int u, unsigned int g) { errno = ENOSYS; return -1; }
static inline int pause(void) { errno = ENOSYS; return -1; }
static inline unsigned int alarm(unsigned int s) { return 0; }
static inline int pipe(int fds[2]) { return _pipe(fds, 65536, _O_BINARY); }
static inline pid_t waitpid(pid_t p, int* st, int o) { errno = ECHILD; return -1; }
static inline char* ctime_r(const time_t* t, char* b) { return ctime_s(b, 26, t) == 0 ? b : NULL; }
static inline char* asctime_r(const struct tm* t, char* b) { return asctime_s(b, 26, t) == 0 ? b : NULL; }
static inline struct tm* localtime_r(const time_t* t, struct tm* r) { return localtime_s(r, t) == 0 ? r : NULL; }
static inline struct tm* gmtime_r(const time_t* t, struct tm* r) { return gmtime_s(r, t) == 0 ? r : NULL; }
static inline char* strptime(const char* s, const char* f, struct tm* t) { return NULL; }
static inline char* strptime_l(const char* s, const char* f, struct tm* t, void* l) { return NULL; }
static inline size_t strftime_l(char* b, size_t n, const char* f, const struct tm* t, void* l) { return strftime(b, n, f, t); }
#define SHIM_CTYPE_L(n) static inline int n##_l(int c, void* l) { return n(c); }
SHIM_CTYPE_L(isalnum)
SHIM_CTYPE_L(isalpha)
SHIM_CTYPE_L(isblank)
SHIM_CTYPE_L(iscntrl)
SHIM_CTYPE_L(isdigit)
SHIM_CTYPE_L(isgraph)
SHIM_CTYPE_L(islower)
SHIM_CTYPE_L(isprint)
SHIM_CTYPE_L(ispunct)
SHIM_CTYPE_L(isspace)
SHIM_CTYPE_L(isupper)
SHIM_CTYPE_L(isxdigit)
SHIM_CTYPE_L(tolower)
SHIM_CTYPE_L(toupper)
#include <winsock2.h>
#include <windows.h>
#include <string.h>
typedef unsigned int uid_t;
typedef unsigned int gid_t;
static inline ssize_t pread(int fd, void* buf, size_t n, off_t off) {
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    OVERLAPPED ov = {0};
    ov.Offset = (DWORD)((uint64_t)off & 0xffffffffu);
    ov.OffsetHigh = (DWORD)((uint64_t)off >> 32);
    DWORD r = 0;
    if (!ReadFile(h, buf, (DWORD)n, &r, &ov)) {
        if (GetLastError() == ERROR_HANDLE_EOF) return 0;
        errno = EIO;
        return -1;
    }
    return (ssize_t)r;
}
static inline ssize_t pwrite(int fd, const void* buf, size_t n, off_t off) {
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    OVERLAPPED ov = {0};
    ov.Offset = (DWORD)((uint64_t)off & 0xffffffffu);
    ov.OffsetHigh = (DWORD)((uint64_t)off >> 32);
    DWORD w = 0;
    if (!WriteFile(h, buf, (DWORD)n, &w, &ov)) { errno = EIO; return -1; }
    return (ssize_t)w;
}
static inline int fsync(int fd) { return _commit(fd); }
static inline int fdatasync(int fd) { return _commit(fd); }
static inline void sync(void) {}
static inline int getpagesize(void) { return 4096; }
static inline int getdtablesize(void) { return 2048; }
static inline int lockf(int fd, int cmd, off_t len) { errno = ENOSYS; return -1; }
static inline long pathconf(const char* p, int n) { errno = ENOSYS; return -1; }
static inline ssize_t readlink(const char* p, char* b, size_t n) { errno = ENOSYS; return -1; }
static inline int symlink(const char* a, const char* b) { errno = ENOSYS; return -1; }
static inline int setuid(uid_t u) { return 0; }
static inline int setgid(gid_t g) { return 0; }
static inline int seteuid(uid_t u) { return 0; }
static inline int setegid(gid_t g) { return 0; }
static inline int setreuid(uid_t r, uid_t e) { return 0; }
static inline int setregid(gid_t r, gid_t e) { return 0; }
static inline char* strsignal(int s) { return (char*)"Unknown signal"; }
static inline char* strsep(char** sp, const char* d) {
    char* s = *sp;
    if (!s) return NULL;
    char* e = s + strcspn(s, d);
    if (*e) { *e = 0; *sp = e + 1; } else *sp = NULL;
    return s;
}
static inline void* memmem(const void* h, size_t hl, const void* n, size_t nl) {
    if (!nl) return (void*)h;
    if (hl < nl) return NULL;
    const char* p = (const char*)h;
    for (size_t i = 0; i + nl <= hl; i++)
        if (p[i] == ((const char*)n)[0] && memcmp(p + i, n, nl) == 0) return (void*)(p + i);
    return NULL;
}
static inline int strcoll_l(const char* a, const char* b, void* l) { return strcoll(a, b); }
static inline size_t strxfrm_l(char* d, const char* s, size_t n, void* l) { return strxfrm(d, s, n); }
static inline int bcmp(const void* a, const void* b, size_t n) { return memcmp(a, b, n); }
static inline void bcopy(const void* s, void* d, size_t n) { memmove(d, s, n); }
static inline void bzero(void* d, size_t n) { memset(d, 0, n); }
static inline int ffs(int i) { return __builtin_ffs(i); }
static inline char* index(const char* s, int c) { return strchr((char*)s, c); }
#include <wctype.h>
#include <wchar.h>
static inline char* rindex(const char* s, int c) { return strrchr((char*)s, c); }
static inline int getpriority(int w, int who) { return 0; }
typedef void* locale_t;
static inline locale_t newlocale(int m, const char* n, locale_t b) { return (locale_t)1; }
static inline locale_t uselocale(locale_t l) { return (locale_t)1; }
static inline void freelocale(locale_t l) {}
static inline size_t mbsnrtowcs(wchar_t* d, const char** s, size_t nms, size_t len, mbstate_t* ps) { errno = EILSEQ; return (size_t)-1; }
static inline size_t wcsnrtombs(char* d, const wchar_t** s, size_t nwc, size_t len, mbstate_t* ps) { errno = EILSEQ; return (size_t)-1; }
static inline int wcscoll_l(const wchar_t* a, const wchar_t* b, void* l) { return wcscoll(a, b); }
static inline size_t wcsxfrm_l(wchar_t* d, const wchar_t* s, size_t n, void* l) { return wcsxfrm(d, s, n); }
#define SHIM_WCTYPE_L(n) static inline int n##_l(wint_t c, void* l) { return n(c); }
SHIM_WCTYPE_L(iswlower)
SHIM_WCTYPE_L(iswupper)
SHIM_WCTYPE_L(iswalpha)
SHIM_WCTYPE_L(iswdigit)
SHIM_WCTYPE_L(iswxdigit)
SHIM_WCTYPE_L(iswspace)
SHIM_WCTYPE_L(iswpunct)
SHIM_WCTYPE_L(iswprint)
SHIM_WCTYPE_L(iswcntrl)
SHIM_WCTYPE_L(iswblank)
static inline wint_t towlower_l(wint_t c, void* l) { return towlower(c); }
static inline wint_t towupper_l(wint_t c, void* l) { return towupper(c); }
