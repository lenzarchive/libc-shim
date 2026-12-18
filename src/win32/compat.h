#pragma once
#ifdef _WIN32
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
#define lstat64 stat64
static inline int fchmod(int f, mode_t m) { errno = ENOSYS; return -1; }
static inline int fchmodat(int d, const char* p, mode_t m, int f) { errno = ENOSYS; return -1; }
static inline int strerror_r(int e, char* b, size_t n) { return (int)strerror_s(b, n, e); }
#endif
