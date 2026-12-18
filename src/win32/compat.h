#pragma once
#ifdef _WIN32
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#if defined(_WIN64) && !defined(__LP64__)
#define __LP64__ 1
#endif
#include <errno.h>
#include <string.h>
#include <stddef.h>
#include <sys/types.h>
#ifndef ENOTBLK
#define ENOTBLK 40001
#endif
#ifndef EREMOTE
#define EREMOTE 40002
#endif
#ifndef EMULTIHOP
#define EMULTIHOP 40003
#endif
#ifndef EUSERS
#define EUSERS 40004
#endif
#ifndef ESOCKTNOSUPPORT
#define ESOCKTNOSUPPORT 40005
#endif
#ifndef EPFNOSUPPORT
#define EPFNOSUPPORT 40006
#endif
#ifndef ESHUTDOWN
#define ESHUTDOWN 40007
#endif
#ifndef ETOOMANYREFS
#define ETOOMANYREFS 40008
#endif
#ifndef EHOSTDOWN
#define EHOSTDOWN 40009
#endif
#ifndef ESTALE
#define ESTALE 40010
#endif
#ifndef EDQUOT
#define EDQUOT 40011
#endif
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>
#ifndef PTHREAD_STACK_MIN
#define PTHREAD_STACK_MIN 16384
#endif
#undef pthread_atfork
static inline int pthread_atfork(void (*a)(void), void (*b)(void), void (*c)(void)) { return 0; }
static inline int getc_unlocked(FILE* f) { return getc(f); }
static inline int putc_unlocked(int c, FILE* f) { return putc(c, f); }
static inline int feof_unlocked(FILE* f) { return feof(f); }
static inline void flockfile(FILE* f) { _lock_file(f); }
static inline void funlockfile(FILE* f) { _unlock_file(f); }
static inline int ftrylockfile(FILE* f) { _lock_file(f); return 0; }
static inline void setbuffer(FILE* f, char* b, size_t n) { setvbuf(f, b, b ? _IOFBF : _IONBF, n); }
static inline void setlinebuf(FILE* f) { setvbuf(f, NULL, _IOLBF, BUFSIZ); }
static inline ssize_t getdelim(char** lp, size_t* n, int d, FILE* f) {
    if (!lp || !n || !f) { errno = EINVAL; return -1; }
    if (!*lp || !*n) { *n = 128; *lp = (char*)malloc(*n); if (!*lp) return -1; }
    size_t i = 0;
    int c;
    while ((c = getc(f)) != EOF) {
        if (i + 2 >= *n) { size_t m = *n * 2; char* p = (char*)realloc(*lp, m); if (!p) return -1; *lp = p; *n = m; }
        (*lp)[i++] = (char)c;
        if (c == d) break;
    }
    if (i == 0) return -1;
    (*lp)[i] = 0;
    return (ssize_t)i;
}
static inline ssize_t getline(char** lp, size_t* n, FILE* f) { return getdelim(lp, n, '\n', f); }
#ifndef __fsblkcnt_defined
#define __fsblkcnt_defined
typedef unsigned long long fsblkcnt_t;
typedef unsigned long long fsfilcnt_t;
#endif
#ifndef O_NOCTTY
#define O_NOCTTY 0
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#include "posix_extra.h"
#define lstat64 stat64
static inline int fchmod(int f, mode_t m) { errno = ENOSYS; return -1; }
static inline int fchmodat(int d, const char* p, mode_t m, int f) { errno = ENOSYS; return -1; }
static inline int strerror_r(int e, char* b, size_t n) { return (int)strerror_s(b, n, e); }
#endif
