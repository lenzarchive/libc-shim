#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <io.h>
#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <fcntl.h>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <sys/stat.h>
#include "fdops.h"
#include "../stat.h"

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

constexpr int dir_base = 0x3E000000;

struct linux_dirent64_hdr {
    uint64_t d_ino;
    int64_t d_off;
    uint16_t d_reclen;
    uint8_t d_type;
} __attribute__((packed));

static_assert(sizeof(linux_dirent64_hdr) == 19, "bionic linux_dirent64 header is 19 bytes");

struct dir_entry {
    std::string name;
    uint8_t type;
    uint64_t ino;
};

struct dir_state {
    std::wstring path;
    std::vector<dir_entry> entries;
    size_t index = 0;
    int64_t offset = 0;
    bool loaded = false;
};

std::mutex g_dir_mutex;
std::map<int, dir_state> g_dirs;
int g_next_dir = dir_base;

int map_win_error(DWORD e) {
    switch (e) {
        case ERROR_FILE_NOT_FOUND:
        case ERROR_PATH_NOT_FOUND:
        case ERROR_INVALID_NAME:
        case ERROR_BAD_PATHNAME:
            return ENOENT;
        case ERROR_ACCESS_DENIED:
            return EACCES;
        case ERROR_ALREADY_EXISTS:
        case ERROR_FILE_EXISTS:
            return EEXIST;
        case ERROR_DIRECTORY:
            return ENOTDIR;
        case ERROR_NOT_ENOUGH_MEMORY:
        case ERROR_OUTOFMEMORY:
            return ENOMEM;
        case ERROR_INVALID_PARAMETER:
            return EINVAL;
        default:
            return EIO;
    }
}

std::wstring to_wide(const char *s) {
    if (!s || !*s)
        return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 0)
        return {};
    std::wstring w((size_t) n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    while (!w.empty() && w.back() == L'\0')
        w.pop_back();
    return w;
}

std::string to_utf8(const wchar_t *w) {
    if (!w || !*w)
        return {};
    int len = (int) wcslen(w);
    int n = WideCharToMultiByte(CP_UTF8, 0, w, len, nullptr, 0, nullptr, nullptr);
    if (n <= 0)
        return {};
    std::string s((size_t) n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, len, s.data(), n, nullptr, nullptr);
    return s;
}

uint64_t hash_path(const std::wstring &w) {
    uint64_t h = 1469598103934665603ULL;
    for (wchar_t c : w) {
        h ^= (uint64_t) (uint32_t) c;
        h *= 1099511628211ULL;
    }
    return h ? h : 1;
}

size_t dirent_reclen(const std::string &name) {
    return (sizeof(linux_dirent64_hdr) + name.size() + 1 + 7) & ~(size_t) 7;
}

void filetime_to_ts(const FILETIME &ft, int64_t &sec, int64_t &nsec) {
    constexpr uint64_t epoch = 116444736000000000ULL;
    uint64_t t = ((uint64_t) ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    if (t < epoch) {
        sec = 0;
        nsec = 0;
        return;
    }
    uint64_t us = t - epoch;
    sec = (int64_t) (us / 10000000ULL);
    nsec = (int64_t) ((us % 10000000ULL) * 100ULL);
}

int load_dir_entries(dir_state &st) {
    st.entries.clear();
    st.entries.push_back({".", 4, 1});
    st.entries.push_back({"..", 4, 2});
    std::wstring pat = st.path;
    if (!pat.empty() && pat.back() != L'\\' && pat.back() != L'/')
        pat += L'\\';
    pat += L'*';
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            uint8_t type = 8;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
                type = 4;
            else if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
                     fd.dwReserved0 == IO_REPARSE_TAG_SYMLINK)
                type = 10;
            uint64_t ino = hash_path(fd.cFileName);
            st.entries.push_back({to_utf8(fd.cFileName), type, ino});
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    } else {
        DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_NO_MORE_FILES) {
            errno = map_win_error(e);
            return -1;
        }
    }
    st.loaded = true;
    st.index = 0;
    st.offset = 0;
    return 0;
}

bool set_dir_offset(dir_state &st, int64_t target) {
    if (target < 0)
        return false;
    int64_t cur = 0;
    for (size_t i = 0; i < st.entries.size(); ++i) {
        if (cur == target) {
            st.index = i;
            st.offset = cur;
            return true;
        }
        cur += (int64_t) dirent_reclen(st.entries[i].name);
    }
    if (cur == target) {
        st.index = st.entries.size();
        st.offset = cur;
        return true;
    }
    return false;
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

int shim::winfd::open_dir(const char *path) {
    if (!path || !*path) {
        errno = ENOENT;
        return -1;
    }
    std::wstring wide = to_wide(path);
    if (wide.empty()) {
        errno = ENOENT;
        return -1;
    }
    DWORD attr = GetFileAttributesW(wide.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) {
        errno = map_win_error(GetLastError());
        return -1;
    }
    if ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        errno = ENOTDIR;
        return -1;
    }
    std::lock_guard<std::mutex> lock(g_dir_mutex);
    if (g_next_dir >= epoll_base) {
        errno = EMFILE;
        return -1;
    }
    int fd = g_next_dir++;
    dir_state st;
    st.path = wide;
    g_dirs.emplace(fd, std::move(st));
    return fd;
}

bool shim::winfd::is_dir_fd(int fd) {
    std::lock_guard<std::mutex> lock(g_dir_mutex);
    return g_dirs.count(fd) != 0;
}

bool shim::winfd::dir_path(int fd, std::wstring &out) {
    std::lock_guard<std::mutex> lock(g_dir_mutex);
    auto it = g_dirs.find(fd);
    if (it == g_dirs.end()) {
        errno = EBADF;
        return false;
    }
    out = it->second.path;
    return true;
}

int64_t shim::winfd::lseek_dir(int fd, int64_t off, int whence) {
    std::lock_guard<std::mutex> lock(g_dir_mutex);
    auto it = g_dirs.find(fd);
    if (it == g_dirs.end()) {
        errno = EBADF;
        return -1;
    }
    dir_state &st = it->second;
    if (!st.loaded && load_dir_entries(st) != 0)
        return -1;
    int64_t target;
    if (whence == SEEK_SET)
        target = off;
    else if (whence == SEEK_CUR)
        target = st.offset + off;
    else {
        errno = EINVAL;
        return -1;
    }
    if (!set_dir_offset(st, target)) {
        errno = EINVAL;
        return -1;
    }
    return st.offset;
}

int shim::winfd::fstat_dir(int fd, bionic::stat *out) {
    if (!out) {
        errno = EFAULT;
        return -1;
    }
    std::wstring path;
    if (!dir_path(fd, path))
        return -1;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
        errno = map_win_error(GetLastError());
        return -1;
    }
    if ((fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        errno = ENOTDIR;
        return -1;
    }
    *out = {};
    out->st_dev = 0;
    out->st_ino = hash_path(path);
    out->st_mode = S_IFDIR | 0755;
    out->st_nlink = 2;
    out->st_size = 0;
    out->st_blksize = 4096;
    out->st_blocks = 0;
    filetime_to_ts(fad.ftLastAccessTime, out->st_atim.tv_sec, out->st_atim.tv_nsec);
    filetime_to_ts(fad.ftLastWriteTime, out->st_mtim.tv_sec, out->st_mtim.tv_nsec);
    filetime_to_ts(fad.ftCreationTime, out->st_ctim.tv_sec, out->st_ctim.tv_nsec);
    return 0;
}

ssize_t shim::winfd::getdents64(int fd, void *buf, size_t count) {
    if (!buf && count) {
        errno = EFAULT;
        return -1;
    }
    std::lock_guard<std::mutex> lock(g_dir_mutex);
    auto it = g_dirs.find(fd);
    if (it == g_dirs.end()) {
        errno = EBADF;
        return -1;
    }
    dir_state &st = it->second;
    if (!st.loaded && load_dir_entries(st) != 0)
        return -1;
    size_t written = 0;
    size_t idx = st.index;
    int64_t off = st.offset;
    while (idx < st.entries.size()) {
        const dir_entry &e = st.entries[idx];
        size_t reclen = dirent_reclen(e.name);
        if (written + reclen > count) {
            if (written == 0) {
                errno = EINVAL;
                return -1;
            }
            break;
        }
        auto *h = (linux_dirent64_hdr *) ((char *) buf + written);
        memset(h, 0, reclen);
        h->d_ino = e.ino;
        off += (int64_t) reclen;
        h->d_off = off;
        h->d_reclen = (uint16_t) reclen;
        h->d_type = e.type;
        memcpy((char *) h + sizeof(linux_dirent64_hdr), e.name.data(), e.name.size());
        written += reclen;
        ++idx;
    }
    st.index = idx;
    st.offset = off;
    return (ssize_t) written;
}

int shim::winfd::close(int fd) {
    {
        std::lock_guard<std::mutex> lock(g_dir_mutex);
        if (g_dirs.erase(fd))
            return 0;
    }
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
    if (is_dir_fd(fd)) {
        errno = EISDIR;
        return -1;
    }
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
    if (is_dir_fd(fd)) {
        errno = EBADF;
        return -1;
    }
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
