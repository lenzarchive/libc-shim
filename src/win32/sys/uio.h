#pragma once
#include <io.h>
#include <stddef.h>
#include <sys/types.h>
struct iovec { void* iov_base; size_t iov_len; };
static inline ssize_t writev(int fd, const struct iovec* v, int n) {
    ssize_t t = 0;
    for (int i = 0; i < n; i++) {
        int w = _write(fd, v[i].iov_base, (unsigned)v[i].iov_len);
        if (w < 0) return -1;
        t += w;
    }
    return t;
}
