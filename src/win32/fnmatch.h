#pragma once
#define FNM_NOMATCH 1
#define FNM_PATHNAME 1
#define FNM_NOESCAPE 2
#define FNM_PERIOD 4
static inline int fnmatch(const char* p, const char* s, int f) { return FNM_NOMATCH; }
