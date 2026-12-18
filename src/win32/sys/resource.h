#pragma once
#include <stdio.h>
#define RLIMIT_NOFILE 7
struct rlimit { unsigned long long rlim_cur, rlim_max; };
static inline int getrlimit(int r, struct rlimit* l) { l->rlim_cur = l->rlim_max = (unsigned long long)_getmaxstdio(); return 0; }
