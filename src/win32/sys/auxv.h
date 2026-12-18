#pragma once
#include <errno.h>
static inline unsigned long long getauxval(unsigned long long t) { errno = ENOENT; return 0; }
#define AT_RANDOM 25
