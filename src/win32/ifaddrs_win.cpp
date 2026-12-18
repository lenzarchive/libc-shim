#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "ifaddrs.h"

static sockaddr *copy_sa(const sockaddr *sa, size_t len) {
    auto *r = (sockaddr *) calloc(1, sizeof(sockaddr_storage));
    memcpy(r, sa, len);
    return r;
}

static sockaddr *make_mask(int family, unsigned prefix) {
    auto *r = (sockaddr *) calloc(1, sizeof(sockaddr_storage));
    r->sa_family = (ADDRESS_FAMILY) family;
    unsigned char *bytes;
    unsigned total;
    if (family == AF_INET) {
        bytes = (unsigned char *) &((sockaddr_in *) r)->sin_addr;
        total = 32;
    } else {
        bytes = (unsigned char *) &((sockaddr_in6 *) r)->sin6_addr;
        total = 128;
    }
    if (prefix > total)
        prefix = total;
    for (unsigned i = 0; i < prefix; i++)
        bytes[i / 8] |= (unsigned char) (0x80 >> (i % 8));
    return r;
}

int getifaddrs(struct ifaddrs **out) {
    ULONG size = 16384;
    std::vector<unsigned char> buf;
    ULONG rc;
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    for (int i = 0; i < 4; i++) {
        buf.resize(size);
        rc = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, (PIP_ADAPTER_ADDRESSES) buf.data(), &size);
        if (rc != ERROR_BUFFER_OVERFLOW)
            break;
    }
    if (rc != NO_ERROR) {
        errno = EIO;
        return -1;
    }
    ifaddrs *head = nullptr, *tail = nullptr;
    for (auto a = (PIP_ADAPTER_ADDRESSES) buf.data(); a; a = a->Next) {
        bool loopback = a->IfType == IF_TYPE_SOFTWARE_LOOPBACK;
        char name[32];
        if (loopback)
            snprintf(name, sizeof(name), "lo");
        else
            snprintf(name, sizeof(name), "eth%lu", (unsigned long) a->IfIndex);
        for (auto u = a->FirstUnicastAddress; u; u = u->Next) {
            int fam = u->Address.lpSockaddr->sa_family;
            if (fam != AF_INET && fam != AF_INET6)
                continue;
            auto *n = (ifaddrs *) calloc(1, sizeof(ifaddrs));
            n->ifa_name = strdup(name);
            n->ifa_addr = copy_sa(u->Address.lpSockaddr, (size_t) u->Address.iSockaddrLength);
            n->ifa_netmask = make_mask(fam, u->OnLinkPrefixLength);
            n->ifa_flags = 0;
            if (a->OperStatus == IfOperStatusUp)
                n->ifa_flags |= IFF_UP | IFF_RUNNING;
            if (loopback)
                n->ifa_flags |= IFF_LOOPBACK;
            else if (fam == AF_INET)
                n->ifa_flags |= IFF_BROADCAST;
            if (!(a->Flags & IP_ADAPTER_NO_MULTICAST))
                n->ifa_flags |= IFF_MULTICAST;
            if (tail)
                tail->ifa_next = n;
            else
                head = n;
            tail = n;
        }
    }
    *out = head;
    return 0;
}

void freeifaddrs(struct ifaddrs *p) {
    while (p) {
        ifaddrs *n = p->ifa_next;
        free(p->ifa_name);
        free(p->ifa_addr);
        free(p->ifa_netmask);
        free(p->ifa_broadaddr);
        free(p);
        p = n;
    }
}
