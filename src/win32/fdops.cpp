#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <io.h>
#include <algorithm>
#include <cerrno>
#include <climits>
#include <fcntl.h>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <vector>
#include "fdops.h"

extern "C" unsigned char __stdcall SystemFunction036(void *, unsigned long);

namespace {

struct WsaInit {
    WsaInit() {
        WSADATA d;
        WSAStartup(MAKEWORD(2, 2), &d);
    }
};
WsaInit g_wsa_init;

constexpr uint32_t EP_IN = 0x1, EP_OUT = 0x4, EP_ERR = 0x8, EP_HUP = 0x10, EP_ONESHOT = 1u << 30;
constexpr int EP_ADD = 1, EP_DEL = 2, EP_MOD = 3;
constexpr int EFD_NONBLOCK_FLAG = 0x800;
constexpr int epoll_base = 0x3F000000;

struct epoll_inst {
    std::mutex m;
    std::map<int, std::pair<uint32_t, uint64_t>> fds;
};

std::mutex g_eps_mutex;
std::map<int, std::shared_ptr<epoll_inst>> g_eps;
int g_next_ep = epoll_base;

std::shared_ptr<epoll_inst> find_ep(int fd) {
    if (fd < epoll_base)
        return nullptr;
    std::lock_guard<std::mutex> lock(g_eps_mutex);
    auto it = g_eps.find(fd);
    return it == g_eps.end() ? nullptr : it->second;
}

std::mutex g_rand_mutex;
std::set<int> g_rand_fds;

bool is_rand_fd(int fd) {
    std::lock_guard<std::mutex> lock(g_rand_mutex);
    return g_rand_fds.count(fd) != 0;
}

bool is_socket(int fd) {
    if (fd < 3)
        return false;
    int type = 0;
    int len = sizeof(type);
    return getsockopt((SOCKET) (unsigned) fd, SOL_SOCKET, SO_TYPE, (char *) &type, &len) == 0;
}

}

int shim::winfd::open_random() {
    int fd = ::_open("NUL", _O_RDONLY | _O_BINARY);
    if (fd < 0)
        return -1;
    std::lock_guard<std::mutex> lock(g_rand_mutex);
    g_rand_fds.insert(fd);
    return fd;
}

int shim::winfd::close(int fd) {
    {
        std::lock_guard<std::mutex> lock(g_rand_mutex);
        if (g_rand_fds.erase(fd))
            return ::close(fd);
    }
    {
        std::lock_guard<std::mutex> lock(g_eps_mutex);
        if (g_eps.erase(fd))
            return 0;
    }
    if (is_socket(fd))
        return ::closesocket((SOCKET) (unsigned) fd) == 0 ? 0 : -1;
    return ::close(fd);
}

ssize_t shim::winfd::read(int fd, void *buf, size_t n) {
    if (is_rand_fd(fd)) {
        unsigned char *p = (unsigned char *) buf;
        size_t total = 0;
        while (total < n) {
            unsigned long c = (unsigned long) std::min<size_t>(n - total, 65536);
            if (!SystemFunction036(p + total, c)) {
                errno = EIO;
                return total ? (ssize_t) total : -1;
            }
            total += c;
        }
        return (ssize_t) total;
    }
    if (is_socket(fd)) {
        int r = ::recv((SOCKET) (unsigned) fd, (char *) buf, (int) std::min<size_t>(n, INT_MAX), 0);
        return r < 0 ? -1 : r;
    }
    return ::read(fd, buf, (unsigned int) std::min<size_t>(n, INT_MAX));
}

ssize_t shim::winfd::write(int fd, const void *buf, size_t n) {
    if (is_socket(fd)) {
        int r = ::send((SOCKET) (unsigned) fd, (const char *) buf, (int) std::min<size_t>(n, INT_MAX), 0);
        return r < 0 ? -1 : r;
    }
    return ::write(fd, buf, (unsigned int) std::min<size_t>(n, INT_MAX));
}

int shim::winfd::epoll_create(int size) {
    if (size <= 0) {
        errno = EINVAL;
        return -1;
    }
    return epoll_create1(0);
}

int shim::winfd::epoll_create1(int flags) {
    std::lock_guard<std::mutex> lock(g_eps_mutex);
    int id = g_next_ep++;
    g_eps[id] = std::make_shared<epoll_inst>();
    return id;
}

int shim::winfd::epoll_ctl(int epfd, int op, int fd, bepoll_event *ev) {
    auto ep = find_ep(epfd);
    if (!ep) {
        errno = EBADF;
        return -1;
    }
    std::lock_guard<std::mutex> lock(ep->m);
    if (op == EP_DEL) {
        if (!ep->fds.erase(fd)) {
            errno = ENOENT;
            return -1;
        }
        return 0;
    }
    if (!ev) {
        errno = EFAULT;
        return -1;
    }
    if (op == EP_ADD) {
        if (!is_socket(fd)) {
            errno = EPERM;
            return -1;
        }
        if (ep->fds.count(fd)) {
            errno = EEXIST;
            return -1;
        }
        uint32_t e = ev->events;
        uint64_t d = ev->data;
        ep->fds[fd] = {e, d};
        return 0;
    }
    if (op == EP_MOD) {
        auto it = ep->fds.find(fd);
        if (it == ep->fds.end()) {
            errno = ENOENT;
            return -1;
        }
        uint32_t e = ev->events;
        uint64_t d = ev->data;
        it->second = {e, d};
        return 0;
    }
    errno = EINVAL;
    return -1;
}

int shim::winfd::epoll_wait(int epfd, bepoll_event *events, int maxevents, int timeout) {
    auto ep = find_ep(epfd);
    if (!ep) {
        errno = EBADF;
        return -1;
    }
    if (maxevents <= 0 || !events) {
        errno = EINVAL;
        return -1;
    }
    ULONGLONG start = GetTickCount64();
    for (;;) {
        std::vector<WSAPOLLFD> pfds;
        {
            std::lock_guard<std::mutex> lock(ep->m);
            for (auto &e : ep->fds) {
                WSAPOLLFD p = {};
                p.fd = (SOCKET) (unsigned) e.first;
                if (e.second.first & EP_IN)
                    p.events |= POLLRDNORM;
                if (e.second.first & EP_OUT)
                    p.events |= POLLWRNORM;
                pfds.push_back(p);
            }
        }
        int slice = 50;
        if (timeout >= 0) {
            ULONGLONG elapsed = GetTickCount64() - start;
            int remaining = elapsed >= (ULONGLONG) timeout ? 0 : (int) ((ULONGLONG) timeout - elapsed);
            slice = std::min(slice, remaining);
        }
        int n;
        if (pfds.empty()) {
            Sleep((DWORD) slice);
            n = 0;
        } else {
            n = WSAPoll(pfds.data(), (ULONG) pfds.size(), slice);
            if (n < 0)
                return -1;
        }
        if (n > 0) {
            int out = 0;
            std::lock_guard<std::mutex> lock(ep->m);
            for (auto &p : pfds) {
                if (!p.revents || out >= maxevents)
                    continue;
                auto it = ep->fds.find((int) p.fd);
                if (it == ep->fds.end())
                    continue;
                uint32_t ev = 0;
                if (p.revents & (POLLRDNORM | POLLRDBAND))
                    ev |= EP_IN;
                if (p.revents & POLLWRNORM)
                    ev |= EP_OUT;
                if (p.revents & (POLLERR | POLLNVAL))
                    ev |= EP_ERR;
                if (p.revents & POLLHUP)
                    ev |= EP_HUP;
                events[out].events = ev;
                events[out].data = it->second.second;
                out++;
                if (it->second.first & EP_ONESHOT)
                    it->second.first = EP_ONESHOT;
            }
            if (out > 0)
                return out;
        }
        if (timeout >= 0 && GetTickCount64() - start >= (ULONGLONG) timeout)
            return 0;
    }
}

int shim::winfd::eventfd(unsigned int initval, int flags) {
    SOCKET s = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (s == INVALID_SOCKET)
        return -1;
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int len = sizeof(addr);
    if (::bind(s, (sockaddr *) &addr, sizeof(addr)) != 0 ||
        ::getsockname(s, (sockaddr *) &addr, &len) != 0 ||
        ::connect(s, (sockaddr *) &addr, sizeof(addr)) != 0) {
        ::closesocket(s);
        return -1;
    }
    if (flags & EFD_NONBLOCK_FLAG) {
        __ms_u_long nb = 1;
        ::ioctlsocket(s, FIONBIO, &nb);
    }
    if (initval) {
        uint64_t v = initval;
        ::send(s, (const char *) &v, sizeof(v), 0);
    }
    return (int) s;
}

extern "C" int shim_win_setpriority(int which, int who, int prio) {
    if (which != 0) {
        errno = EINVAL;
        return -1;
    }
    HANDLE h = who == 0 ? GetCurrentThread() : OpenThread(THREAD_SET_INFORMATION, FALSE, (DWORD) who);
    if (!h) {
        errno = ESRCH;
        return -1;
    }
    int p = prio <= -10 ? THREAD_PRIORITY_HIGHEST : prio < 0 ? THREAD_PRIORITY_ABOVE_NORMAL : prio == 0 ? THREAD_PRIORITY_NORMAL : prio < 10 ? THREAD_PRIORITY_BELOW_NORMAL : THREAD_PRIORITY_LOWEST;
    BOOL ok = SetThreadPriority(h, p);
    if (who != 0)
        CloseHandle(h);
    if (!ok) {
        errno = EPERM;
        return -1;
    }
    return 0;
}
