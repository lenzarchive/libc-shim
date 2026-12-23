#include "no-fortify.h"
#include "file_misc.h"

#ifdef __FreeBSD__
// HACKHACK
#define EPOLL_SHIM_DETAIL_COMMON_H_
#endif
#include <sys/ioctl.h>
#include <net/if.h>
#include <fcntl.h>
#include <stdexcept>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include "network.h"
#include "errno.h"
#include "iorewrite.h"
#include "variadic.h"
#ifdef _WIN32
#include <io.h>
#include <vector>
#include "win32/fdops.h"
#include "win32/net_win.h"

#ifdef _WIN32
static bool is_random_device(const char *p) {
    return p && (strcmp(p, "/dev/urandom") == 0 || strcmp(p, "/dev/random") == 0);
}
#endif
#endif

using namespace shim;

int bionic::to_host_file_status_flags(bionic::file_status_flags flags) {
    using flag = file_status_flags;

    int ret = 0;
    if ((uint32_t) flags & (uint32_t) flag::RDONLY) ret |= O_RDONLY;
    if ((uint32_t) flags & (uint32_t) flag::WRONLY) ret |= O_WRONLY;
    if ((uint32_t) flags & (uint32_t) flag::RDWR) ret |= O_RDWR;
    if ((uint32_t) flags & (uint32_t) flag::CREAT) ret |= O_CREAT;
    if ((uint32_t) flags & (uint32_t) flag::EXCL) ret |= O_EXCL;
    if ((uint32_t) flags & (uint32_t) flag::NOCTTY) ret |= O_NOCTTY;
    if ((uint32_t) flags & (uint32_t) flag::TRUNC) ret |= O_TRUNC;
    if ((uint32_t) flags & (uint32_t) flag::APPEND) ret |= O_APPEND;
    if ((uint32_t) flags & (uint32_t) flag::NONBLOCK) ret |= O_NONBLOCK;
    if ((uint32_t) flags & (uint32_t) flag::CLOEXEC) ret |= O_CLOEXEC;
#ifdef _WIN32
    ret |= _O_BINARY;
#endif
    return ret;
}

bionic::file_status_flags bionic::from_host_file_status_flags(int flags) {
    using flag = file_status_flags;
    if (((uint32_t) flags & (~(uint32_t) flag::KNOWN_FLAGS)) != 0)
        handle_runtime_error("Unsupported fd flag used %d", flags);

    int ret = 0;
    // flag::([^)]+)\).*\|= ([^;]+);
    // $2) ret |= (int)flag::$1;
    if ((uint32_t) flags & (uint32_t) O_RDONLY) ret |= (int)flag::RDONLY;
    if ((uint32_t) flags & (uint32_t) O_WRONLY) ret |= (int)flag::WRONLY;
    if ((uint32_t) flags & (uint32_t) O_RDWR) ret |= (int)flag::RDWR;
    if ((uint32_t) flags & (uint32_t) O_CREAT) ret |= (int)flag::CREAT;
    if ((uint32_t) flags & (uint32_t) O_EXCL) ret |= (int)flag::EXCL;
    if ((uint32_t) flags & (uint32_t) O_NOCTTY) ret |= (int)flag::NOCTTY;
    if ((uint32_t) flags & (uint32_t) O_TRUNC) ret |= (int)flag::TRUNC;
    if ((uint32_t) flags & (uint32_t) O_APPEND) ret |= (int)flag::APPEND;
    if ((uint32_t) flags & (uint32_t) O_NONBLOCK) ret |= (int)flag::NONBLOCK;
    if ((uint32_t) flags & (uint32_t) O_CLOEXEC) ret |= (int)flag::CLOEXEC;

    return (bionic::file_status_flags)ret;
}

#if defined(_SIZEOF_ADDR_IFREQ)
#define NEXT_INTERFACE(ifr) ((struct ifreq *) \
	((char *) ifr + _SIZEOF_ADDR_IFREQ(*ifr)))
#define IFREQ_SIZE(ifr) _SIZEOF_ADDR_IFREQ(*ifr)
#elif defined(HAS_SA_LEN)
#define NEXT_INTERFACE(ifr) ((struct ifreq *) \
	((char *) ifr + sizeof(ifr->ifr_name) + ifr->ifr_addr.sa_len))
#define IFREQ_SIZE(ifr) (sizeof(ifr->ifr_name) + ifr->ifr_addr.sa_len)
#else
#define NEXT_INTERFACE(ifr) (ifr + 1)
#define IFREQ_SIZE(ifr) sizeof(ifr[0])
#endif

#ifdef _WIN32
int shim::ioctl(int fd, bionic::ioctl_index cmd, void *arg) {
    if (cmd == bionic::ioctl_index::FILE_NBIO) {
        __ms_u_long v = *(int *) arg;
        return ::ioctlsocket((SOCKET) fd, FIONBIO, &v);
    }
    if (cmd == bionic::ioctl_index::FILE_NREAD) {
        __ms_u_long v = 0;
        if (::ioctlsocket((SOCKET) (unsigned) fd, FIONREAD, &v) != 0)
            return -1;
        *(int *) arg = (int) v;
        return 0;
    }
    errno = ENOSYS;
    return -1;
}
#else
int shim::ioctl(int fd, bionic::ioctl_index cmd, void *arg) {
    switch (cmd) {
        case bionic::ioctl_index::FILE_NBIO:
            return ::ioctl(fd, FIONBIO, arg);
        case bionic::ioctl_index::SOCKET_CGIFNETMASK: {
            auto buf = (bionic::ifreq *) arg;
            ifreq r {};
            bionic::to_host(&buf->addr, &r.ifr_addr);
            strncpy(r.ifr_name, buf->name, 16);
            r.ifr_name[15] = 0;
            int ret = ::ioctl(fd, SIOCGIFNETMASK, &r);
            if (ret < 0)
                return ret;
            bionic::from_host(&r.ifr_addr, &buf->addr);
            strncpy(buf->name, r.ifr_name, 16);
            buf->name[15] = 0;
            return ret;
        }
        case bionic::ioctl_index::SOCKET_CGIFCONF: {
            auto buf = (bionic::ifconf *) arg;
            size_t cnt = buf->len / sizeof(bionic::ifreq);
            auto hibuf = new ifreq[cnt];
            ifconf hbuf {};
            hbuf.ifc_len = cnt * sizeof(ifreq);
            hbuf.ifc_ifcu.ifcu_req = hibuf;
            int ret = ::ioctl(fd, SIOCGIFCONF, &hbuf);
            if (ret < 0)
                return ret;
            size_t maxcnt = cnt;
            cnt = 0;
            for (auto cur = hbuf.ifc_req, end = (struct ifreq *)(hbuf.ifc_buf + hbuf.ifc_len); cur < end && cnt < maxcnt; cur = NEXT_INTERFACE(cur)) {
                strncpy(buf->req[cnt].name, cur->ifr_name, 16);
                buf->req[cnt].name[15] = 0;
                // macOS and (bsd) also return AF_LINK and AF_INET6,
                // for linux is only AF_INET is allowed
                if (cur->ifr_addr.sa_family == AF_INET) {
                bionic::from_host(&cur->ifr_addr, &buf->req[cnt].addr);
                    bionic::to_host(&buf->req[cnt].addr, &cur->ifr_addr);
                cnt++;
                }
            }
            buf->len = cnt * sizeof(bionic::ifreq);
            delete[] hibuf;
            return ret;
        }
        default:
            return 0;
    }
}

#endif

int shim::open(const char *pathname, bionic::file_status_flags flags, ...) {
    va_list ap;
    mode_t mode = 0;

    int hflags = bionic::to_host_file_status_flags(flags);
    if (hflags & O_CREAT) { 
        va_start(ap, flags);
        mode = (mode_t) va_arg(ap, int);
        va_end(ap);
    }

#ifdef _WIN32
    if (is_random_device(pathname))
        return winfd::open_random();
    if (((uint32_t) flags & (uint32_t) bionic::file_status_flags::DIRECTORY) != 0) {
        int ret = winfd::open_dir(iorewrite0(pathname).data());
        bionic::update_errno();
        return ret;
    }
#endif
    int ret = ::open(iorewrite0(pathname).data(), hflags, mode);
    bionic::update_errno();
    return ret;
}

#ifdef _WIN32
int shim::openat(int dirfd, const char *pathname, bionic::file_status_flags flags, ...) {
    va_list ap;
    mode_t mode = 0;

    int hflags = bionic::to_host_file_status_flags(flags);
    if (hflags & O_CREAT) {
        va_start(ap, flags);
        mode = (mode_t) va_arg(ap, int);
        va_end(ap);
    }

    bool absolute = pathname && (pathname[0] == '/' || pathname[0] == '\\' || (pathname[0] && pathname[1] == ':'));
    if (dirfd != -100 && !absolute) {
        errno = ENOSYS;
        return -1;
    }
#ifdef _WIN32
    if (is_random_device(pathname))
        return winfd::open_random();
    if (((uint32_t) flags & (uint32_t) bionic::file_status_flags::DIRECTORY) != 0) {
        int ret = winfd::open_dir(iorewrite0(pathname).data());
        bionic::update_errno();
        return ret;
    }
#endif
    int ret = ::open(iorewrite0(pathname).data(), hflags, mode);
    bionic::update_errno();
    return ret;
}
#else
int shim::openat(int dirfd, const char *pathname, bionic::file_status_flags flags, ...) {
    va_list ap;
    mode_t mode = 0;

    int hflags = bionic::to_host_file_status_flags(flags);
    if (hflags & O_CREAT) {
        va_start(ap, flags);
        mode = (mode_t) va_arg(ap, int);
        va_end(ap);
    }

    int ret = ::openat(dirfd, iorewrite0(pathname).data(), hflags, mode);
    bionic::update_errno();
    return ret;
}

#endif

int shim::open_2(const char *pathname, bionic::file_status_flags flags) {
    int hflags = bionic::to_host_file_status_flags(flags);
#ifdef _WIN32
    if (is_random_device(pathname))
        return winfd::open_random();
#endif
    int ret = ::open(pathname, hflags, 0);
    bionic::update_errno();
    return ret;
}

int shim::open_3(const char *pathname, bionic::file_status_flags flags, int mode) {
    int hflags = bionic::to_host_file_status_flags(flags);
#ifdef _WIN32
    if (is_random_device(pathname))
        return winfd::open_random();
#endif
    int ret = ::open(iorewrite0(pathname).data(), hflags, mode);
    bionic::update_errno();
    return ret;
}

#ifdef _WIN32
namespace {
struct win_flock {
    int16_t l_type;
    int16_t l_whence;
    int64_t l_start;
    int64_t l_len;
    int32_t l_pid;
};

int win_dupfd(int fd, int minfd) {
    int type = 0;
    int len = sizeof(type);
    if (::getsockopt((SOCKET) (unsigned) fd, SOL_SOCKET, SO_TYPE, (char *) &type, &len) == 0) {
        WSAPROTOCOL_INFOW pi;
        if (::WSADuplicateSocketW((SOCKET) (unsigned) fd, GetCurrentProcessId(), &pi) != 0) {
            errno = EBADF;
            return -1;
        }
        SOCKET s = ::WSASocketW(FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, &pi, 0, WSA_FLAG_OVERLAPPED);
        if (s == INVALID_SOCKET) {
            errno = EMFILE;
            return -1;
        }
        return (int) (unsigned) s;
    }
    if (minfd < 0 || minfd > 2048) {
        errno = EINVAL;
        return -1;
    }
    std::vector<int> held;
    int r = ::dup(fd);
    while (r >= 0 && r < minfd) {
        held.push_back(r);
        r = ::dup(fd);
    }
    int saved = errno;
    for (int h : held)
        ::close(h);
    errno = saved;
    return r;
}

int win_setlk(int fd, bool wait, const win_flock *fl) {
    HANDLE h = (HANDLE) _get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) {
        errno = EBADF;
        return -1;
    }
    int64_t start = fl->l_start;
    if (fl->l_whence == 1) {
        LARGE_INTEGER zero, cur;
        zero.QuadPart = 0;
        if (!SetFilePointerEx(h, zero, &cur, FILE_CURRENT)) {
            errno = EBADF;
            return -1;
        }
        start += cur.QuadPart;
    } else if (fl->l_whence == 2) {
        LARGE_INTEGER size;
        if (!GetFileSizeEx(h, &size)) {
            errno = EBADF;
            return -1;
        }
        start += size.QuadPart;
    } else if (fl->l_whence != 0) {
        errno = EINVAL;
        return -1;
    }
    if (start < 0 || fl->l_len < 0) {
        errno = EINVAL;
        return -1;
    }
    uint64_t len = fl->l_len ? (uint64_t) fl->l_len : (uint64_t) INT64_MAX - (uint64_t) start;
    OVERLAPPED ov = {};
    ov.Offset = (DWORD) ((uint64_t) start & 0xffffffffu);
    ov.OffsetHigh = (DWORD) ((uint64_t) start >> 32);
    DWORD lo = (DWORD) (len & 0xffffffffu);
    DWORD hi = (DWORD) (len >> 32);
    if (fl->l_type == 2) {
        if (UnlockFileEx(h, 0, lo, hi, &ov) || GetLastError() == ERROR_NOT_LOCKED)
            return 0;
        errno = EINVAL;
        return -1;
    }
    if (fl->l_type != 0 && fl->l_type != 1) {
        errno = EINVAL;
        return -1;
    }
    DWORD flags = (fl->l_type == 1 ? LOCKFILE_EXCLUSIVE_LOCK : 0) | (wait ? 0 : LOCKFILE_FAIL_IMMEDIATELY);
    if (LockFileEx(h, flags, 0, lo, hi, &ov))
        return 0;
    DWORD e = GetLastError();
    errno = e == ERROR_LOCK_VIOLATION ? EAGAIN : e == ERROR_ACCESS_DENIED ? EACCES : e == ERROR_INVALID_HANDLE ? EBADF : EINVAL;
    return -1;
}
}

int shim::fcntl(int fd, bionic::fcntl_index cmd, void *arg) {
    switch (cmd) {
        case bionic::fcntl_index::DUPFD:
        case bionic::fcntl_index::DUPFD_CLOEXEC:
            return win_dupfd(fd, (int) (intptr_t) arg);
        case bionic::fcntl_index::SETLK:
        case bionic::fcntl_index::SETLKW:
            if (!arg) {
                errno = EFAULT;
                return -1;
            }
            return win_setlk(fd, cmd == bionic::fcntl_index::SETLKW, (const win_flock *) arg);
        case bionic::fcntl_index::GETFD:
        case bionic::fcntl_index::SETFD:
        case bionic::fcntl_index::GETFL:
            return 0;
        case bionic::fcntl_index::SETFL: {
            int type = 0;
            int len = sizeof(type);
            if (::getsockopt((SOCKET) (unsigned) fd, SOL_SOCKET, SO_TYPE, (char *) &type, &len) != 0)
                return 0;
            __ms_u_long v = ((uint32_t) (size_t) arg & (uint32_t) bionic::file_status_flags::NONBLOCK) ? 1 : 0;
            return ::ioctlsocket((SOCKET) (unsigned) fd, FIONBIO, &v) == 0 ? 0 : -1;
        }
        default:
            errno = ENOSYS;
            return -1;
    }
}
#else
int shim::fcntl(int fd, bionic::fcntl_index cmd, void *arg) {
    switch (cmd) {
        case bionic::fcntl_index::SETFD:
            return ::fcntl(fd, F_SETFD, (int)(intptr_t) arg);
        case bionic::fcntl_index::GETFL:
            return (int)bionic::from_host_file_status_flags(::fcntl(fd, F_GETFL));
        case bionic::fcntl_index::SETFL:
            return ::fcntl(fd, F_SETFL, to_host_file_status_flags((bionic::file_status_flags) (size_t) arg));
        case bionic::fcntl_index::SETLK: {
            auto afl = (bionic::flock *) arg;
            struct flock fl {};
            fl.l_type = afl->l_type;
            fl.l_whence = afl->l_whence;
            fl.l_start = afl->l_start;
            fl.l_len = afl->l_len;
            fl.l_pid = afl->l_pid;
            return ::fcntl(fd, F_SETLK, &fl);
        }
        default:
            handle_runtime_error("Unsupported fcntl %d", (int)cmd);
    }
}

#endif

int shim::poll_via_select(pollfd *fds, nfds_t nfds, int timeout) {
    // Mac OS has a broken poll implementation
#ifdef _WIN32
    TIMEVAL t;
#else
    struct timeval t;
#endif
    t.tv_sec = timeout / 1000;
    t.tv_usec = (timeout % 1000) * 1000;

    fd_set r_fdset, w_fdset, e_fdset;
    int maxfd = 0;
    FD_ZERO(&r_fdset);
    FD_ZERO(&w_fdset);
    FD_ZERO(&e_fdset);
    for (nfds_t i = 0; i < nfds; i++) {
        if (fds[i].fd > maxfd)
            maxfd = fds[i].fd;
        if (fds[i].events & POLLIN || fds[i].events & POLLPRI)
            FD_SET(fds[i].fd, &r_fdset);
        if (fds[i].events & POLLOUT)
            FD_SET(fds[i].fd, &w_fdset);
        FD_SET(fds[i].fd, &e_fdset);
    }
    int ret = select(maxfd + 1, &r_fdset, &w_fdset, &e_fdset, &t);
    for (nfds_t i = 0; i < nfds; i++) {
        fds[i].revents = 0;
        if (FD_ISSET(fds[i].fd, &r_fdset))
            fds[i].revents |= POLLIN;
        if (FD_ISSET(fds[i].fd, &w_fdset))
            fds[i].revents |= POLLOUT;
        if (FD_ISSET(fds[i].fd, &e_fdset))
            fds[i].revents |= POLLERR;
    }
    return ret;
}

int shim::__poll_chk(pollfd *fds, nfds_t nfds, int timeout, size_t /*fdslen*/) {
#ifdef __APPLE__
    int ret = poll_via_select(fds, nfds, timeout);
#elif defined(_WIN32)
    int ret = win::poll(fds, nfds, timeout);
#else
    int ret = ::poll(fds, nfds, timeout);
#endif
    bionic::update_errno();
    return ret;
}

int shim::__FD_ISSET_chk(int fd, fd_set *set) {
#ifdef _WIN32
    return (((uint64_t *) set)[fd / 64] >> (fd % 64)) & 1;
#else
    return FD_ISSET(fd, set);
#endif
}

void shim::__FD_CLR_chk(int fd, fd_set *set) {
#ifdef _WIN32
    ((uint64_t *) set)[fd / 64] &= ~(1ull << (fd % 64));
#else
    FD_CLR(fd, set);
#endif
}

void shim::__FD_SET_chk(int fd, fd_set *set) {
#ifdef _WIN32
    ((uint64_t *) set)[fd / 64] |= 1ull << (fd % 64);
#else
    FD_SET(fd, set);
#endif
}

void shim::add_ioctl_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.push_back({"ioctl", WithErrnoUpdate(ioctl)});
}

void shim::add_fcntl_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
#if LIBC_SHIM_DEFINE_VARIADIC || defined(_WIN32)
        {"open", open},
        {"openat", openat},
#else
        // TODO This is wrong
        {"openat", openat},
#endif
        {"__open_2", IOREWRITE1(open_2)},
        // for platforms with ABI incompatible variadic
        {"__libc_shim_open_3", IOREWRITE1(open_3)},
        {"fcntl", WithErrnoUpdate(fcntl)},
    });
}

void shim::add_poll_select_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
#ifdef __APPLE__
        {"poll", poll_via_select},
#elif defined(_WIN32)
        {"poll", WithErrnoUpdate(win::poll)},
#else
        {"poll", WithErrnoUpdate(::poll)},
#endif
        {"__poll_chk", __poll_chk},
#ifdef _WIN32
        {"select", WithErrnoUpdate(win::select)},
#else
        {"select", WithErrnoUpdate(::select)},
#endif

        {"__FD_ISSET_chk", __FD_ISSET_chk},
        {"__FD_CLR_chk", __FD_CLR_chk},
        {"__FD_SET_chk", __FD_SET_chk},
    });
}

void shim::add_epoll_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
#ifdef _WIN32
        {"epoll_create", WithErrnoUpdate(winfd::epoll_create)},
        {"epoll_create1", WithErrnoUpdate(winfd::epoll_create1)},
        {"epoll_ctl", WithErrnoUpdate(winfd::epoll_ctl)},
        {"epoll_wait", WithErrnoUpdate(winfd::epoll_wait)},
#else
        {"epoll_create", WithErrnoUpdate(epoll_create)},
        {"epoll_create1", WithErrnoUpdate(epoll_create1)},
        {"epoll_ctl", WithErrnoUpdate(epoll_ctl)},
        {"epoll_wait", WithErrnoUpdate(epoll_wait)},
#endif
    });
}

void shim::add_eventfd_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
#ifdef _WIN32
        {"eventfd", WithErrnoUpdate(winfd::eventfd)},
#else
        {"eventfd", WithErrnoUpdate(eventfd)},
#endif
    });
}
