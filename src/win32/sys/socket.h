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
#define IPV6_2292DSTOPTS 0x7ff5
#define IPV6_2292RTHDR 0x7ff6
#define IPV6_2292PKTOPTIONS 0x7ff4
#define IPV6_2292HOPLIMIT IPV6_HOPLIMIT
#endif
#ifndef IPV6_IPSEC_POLICY
#define IPV6_IPSEC_POLICY 0x7ff7
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#ifndef MSG_DONTWAIT
#define MSG_DONTWAIT 0
#endif
#ifndef SHUT_RD
#define SHUT_RD SD_RECEIVE
#define SHUT_WR SD_SEND
#define SHUT_RDWR SD_BOTH
#endif
struct mmsghdr;
struct cmsghdr { size_t cmsg_len; int cmsg_level; int cmsg_type; };
static inline struct cmsghdr* __cmsg_nxthdr(struct msghdr* m, struct cmsghdr* c) { return NULL; }
