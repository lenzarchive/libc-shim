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
#ifndef SO_REUSEPORT
#define SO_REUSEPORT SO_REUSEADDR
#endif
#ifndef SO_TIMESTAMP
#define SO_TIMESTAMP 0x7ff0
#endif
#ifndef IP_RECVOPTS
#define IP_RECVOPTS 0x7ff1
#endif
#ifndef IP_RETOPTS
#define IP_RETOPTS 0x7ff2
#endif
#ifndef IP_IPSEC_POLICY
#define IP_IPSEC_POLICY 0x7ff3
#endif
#ifndef IPV6_2292PKTINFO
#define IPV6_2292PKTINFO IPV6_PKTINFO
#define IPV6_2292HOPOPTS IPV6_HOPOPTS
#define IPV6_2292DSTOPTS IPV6_DSTOPTS
#define IPV6_2292RTHDR IPV6_RTHDR
#define IPV6_2292PKTOPTIONS 0x7ff4
#define IPV6_2292HOPLIMIT IPV6_HOPLIMIT
#endif
