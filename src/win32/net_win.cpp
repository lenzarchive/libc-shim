#include "net_win.h"
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

struct guest_timeval {
    int64_t sec;
    int64_t usec;
};

int wait_sockets(std::vector<WSAPOLLFD> &fds, int timeout) {
    if (fds.empty()) {
        Sleep(timeout < 0 ? INFINITE : (DWORD) timeout);
        return 0;
    }
    return WSAPoll(fds.data(), (ULONG) fds.size(), timeout);
}

}

int shim::win::poll(void *ptr, size_t nfds, int timeout) {
    auto guest = (guest_pollfd *) ptr;
    std::vector<WSAPOLLFD> host;
    std::vector<size_t> index;
    for (size_t i = 0; i < nfds; i++) {
        guest[i].revents = 0;
        if (guest[i].fd < 0)
            continue;
        short events = 0;
        if (guest[i].events & 0x41)
            events |= POLLRDNORM;
        if (guest[i].events & 0x104)
            events |= POLLWRNORM;
        host.push_back({(SOCKET) (unsigned) guest[i].fd, events, 0});
        index.push_back(i);
    }
    int ret = wait_sockets(host, timeout);
    if (ret <= 0)
        return ret;
    ret = 0;
    for (size_t j = 0; j < host.size(); j++) {
        short got = host[j].revents;
        short out = 0;
        if (got & POLLRDNORM)
            out |= guest[index[j]].events & 0x41;
        if (got & POLLWRNORM)
            out |= guest[index[j]].events & 0x104;
        if (got & POLLERR)
            out |= 0x8;
        if (got & POLLHUP)
            out |= 0x10;
        if (got & POLLNVAL)
            out |= 0x20;
        guest[index[j]].revents = out;
        if (out)
            ret++;
    }
    return ret;
}

int shim::win::select(int nfds, void *rd, void *wr, void *ex, const void *timeout) {
    if (nfds < 0 || nfds > 1024) {
        WSASetLastError(WSAEINVAL);
        return -1;
    }
    uint64_t *sets[3] = {(uint64_t *) rd, (uint64_t *) wr, (uint64_t *) ex};
    auto has = [&](int s, int fd) { return sets[s] && (sets[s][fd / 64] >> (fd % 64) & 1); };
    std::vector<guest_pollfd> fds;
    for (int fd = 0; fd < nfds; fd++) {
        short events = (has(0, fd) ? 0x1 : 0) | (has(1, fd) ? 0x4 : 0);
        if (events || has(2, fd))
            fds.push_back({fd, events, 0});
    }
    int ms = -1;
    if (timeout) {
        auto t = (const guest_timeval *) timeout;
        ms = (int) (t->sec * 1000 + (t->usec + 999) / 1000);
    }
    if (win::poll(fds.data(), fds.size(), ms) < 0)
        return -1;
    for (auto &f : fds) {
        if (f.revents & 0x20) {
            WSASetLastError(WSAENOTSOCK);
            return -1;
        }
    }
    for (auto set : sets) {
        if (set)
            memset(set, 0, (nfds + 63) / 64 * 8);
    }
    int ret = 0;
    for (auto &f : fds) {
        uint64_t bit = 1ull << (f.fd % 64);
        if (sets[0] && (f.events & 0x1) && (f.revents & 0x19)) {
            sets[0][f.fd / 64] |= bit;
            ret++;
        }
        if (sets[1] && (f.events & 0x4) && (f.revents & 0xc)) {
            sets[1][f.fd / 64] |= bit;
            ret++;
        }
    }
    return ret;
}

bool shim::win::set_nonblock(int fd) {
    __ms_u_long on = 1;
    return ioctlsocket((SOCKET) (unsigned) fd, FIONBIO, &on) == 0;
}

int shim::win::set_timeout(int fd, int option, const void *value, size_t len) {
    if (!value || len < sizeof(guest_timeval)) {
        WSASetLastError(WSAEINVAL);
        return -1;
    }
    auto t = (const guest_timeval *) value;
    DWORD ms = (DWORD) (t->sec * 1000 + (t->usec + 999) / 1000);
    return ::setsockopt((SOCKET) (unsigned) fd, SOL_SOCKET, option, (const char *) &ms, sizeof(ms));
}
