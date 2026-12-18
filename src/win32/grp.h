#pragma once
#include <errno.h>
#include <stddef.h>
static inline int setgroups(size_t n, const unsigned int* g) { errno = ENOSYS; return -1; }
