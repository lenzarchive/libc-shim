#pragma once

#include <cstddef>
#include <cstdint>
#include <sys/types.h>

namespace shim {
namespace winfd {

struct bepoll_event {
    uint32_t events;
    uint64_t data;
} __attribute__((packed));

static_assert(sizeof(bepoll_event) == 12, "bionic x86_64 epoll_event is 12 bytes");

int open_random();
int close(int fd);
ssize_t read(int fd, void *buf, size_t n);
ssize_t write(int fd, const void *buf, size_t n);
int epoll_create(int size);
int epoll_create1(int flags);
int epoll_ctl(int epfd, int op, int fd, bepoll_event *ev);
int epoll_wait(int epfd, bepoll_event *events, int maxevents, int timeout);
int eventfd(unsigned int initval, int flags);

}
}
