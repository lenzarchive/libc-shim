#pragma once
#include <stdint.h>
#include <errno.h>
#define EFD_CLOEXEC 0x80000
#define EFD_NONBLOCK 0x800
#define EFD_SEMAPHORE 1
typedef uint64_t eventfd_t;
static inline int eventfd(unsigned int c, int f) { errno = ENOSYS; return -1; }
static inline int eventfd_read(int fd, eventfd_t* v) { errno = ENOSYS; return -1; }
static inline int eventfd_write(int fd, eventfd_t v) { errno = ENOSYS; return -1; }
