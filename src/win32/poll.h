#pragma once
#include <winsock2.h>
typedef unsigned long nfds_t;
static inline int poll(struct pollfd* f, nfds_t n, int t) { return WSAPoll(f, n, t); }
