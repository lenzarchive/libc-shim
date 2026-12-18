#pragma once
#ifdef _WIN32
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
static inline int strerror_r(int e, char* b, size_t n) { return (int)strerror_s(b, n, e); }
#endif
