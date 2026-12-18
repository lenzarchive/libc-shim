#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#define SOCK_CLOEXEC 0
#define SOCK_NONBLOCK 0
#include <sys/uio.h>
struct msghdr {
    void* msg_name;
    socklen_t msg_namelen;
    struct iovec* msg_iov;
    size_t msg_iovlen;
    void* msg_control;
    size_t msg_controllen;
    int msg_flags;
};
