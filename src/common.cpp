#include "no-fortify.h"
#include <libc_shim.h>

#include <log.h>
#include <stdexcept>
#include <mutex>
#include <vector>
#include <shared_mutex>
#include <unordered_map>
#include "common.h"
#include "pthreads.h"
#include "semaphore.h"
#include "network.h"
#include "dirent.h"
#include "cstdio.h"
#include "errno.h"
#include "ctype_data.h"
#include "stat.h"
#include "file_misc.h"
#include "sysconf.h"
#ifdef _WIN32
#include "win32/va.h"
#include "win32/wchar32.h"
#include "win32/time_win.h"
#include "win32/fdops.h"
#include <io.h>
#include <windows.h>
#endif
#include "system_properties.h"
#include "sched.h"
#include <cmath>
#include <unistd.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <cwctype>
#include <csignal>
#include <cstring>
#ifdef __APPLE__
#include <sys/fcntl.h>
#endif
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/utsname.h>
#include <csetjmp>
#include <clocale>
#include <locale.h>
#include <cerrno>
#include <utime.h>
#include <fnmatch.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <pthread.h>
#include <malloc/malloc.h>
#include <sys/socket.h>
#else
#include <malloc.h>
#endif
#include <sys/uio.h>
#include <syslog.h>
#if !defined(__APPLE__) && !defined(__FreeBSD__)
#include <sys/prctl.h>
#include <sys/auxv.h>
#include <sys/utsname.h>
#else
#include <xlocale.h>
#endif
#ifdef __APPLE__
#if __MAC_OS_X_VERSION_MIN_REQUIRED < 101200
// for macOS 10.10 - 10.11
#include <mach/clock.h>
#include <mach/mach.h>
#endif
#endif
#include <inttypes.h>
#ifdef _WIN32
#include <Processthreadsapi.h>
#elif defined(__APPLE__) || defined(__linux__) || defined(__FreeBSD__)
#include <sys/syscall.h>
#endif
#ifdef __linux__
#include <sys/sendfile.h>
#include <fcntl.h>
#endif
#include "fakesyscall.h"
#include "iorewrite.h"
#include "armhfrewrite.h"
#include "statvfs.h"
#include "variadic.h"
#include <chrono>
#include <unistd.h>
#include <netinet/in.h>
#include <arpa/nameser.h>
#if 0
#include <resolv.h>
#endif
#include <grp.h>

#ifdef __linux__
// glibc introduced arc4random_buf in 2.36
#if defined(__GLIBC__) && !(__GLIBC__ < 2 || __GLIBC__ == 2 && __GLIBC_MINOR__ < 36)
#define HAS_ARC4RANDOM_BUF 1
#else
#include <random>
#endif
#else
// OSX has arc4random_buf
#define HAS_ARC4RANDOM_BUF 1
#endif

using namespace shim;

void shim::handle_runtime_error(const char *fmt, ...) {
    char buf[255];
    va_list l;
    va_start(l, fmt);
    ::vsnprintf(buf, sizeof(buf), fmt, l);
    va_end(l);
    ::fprintf(stderr, "libc-shim runtime error: %s\ns", buf);
    ::fflush(stderr);
    throw std::runtime_error(std::string(buf));
};

#if __i386__ || defined(__arm__)
extern "C" unsigned long __umoddi3(unsigned long a, unsigned long b);
extern "C" unsigned long __udivdi3(unsigned long a, unsigned long b);
extern "C" long __divdi3(long a, long b);
#endif

extern "C" int __cxa_atexit(void (*)(void*), void*, void*);
#ifdef _WIN32
namespace {
struct atexit_entry { void (*f)(void*); void *o; void *d; };
std::mutex atexit_mtx;
std::vector<atexit_entry> atexit_list;
}
static int win_cxa_atexit(void (*f)(void*), void *o, void *d) {
    std::lock_guard<std::mutex> l(atexit_mtx);
    atexit_list.push_back({f, o, d});
    return 0;
}
static void win_cxa_finalize(void *d) {
    for (;;) {
        atexit_entry e;
        {
            std::lock_guard<std::mutex> l(atexit_mtx);
            size_t i = atexit_list.size();
            while (i > 0 && d && atexit_list[i - 1].d != d)
                i--;
            if (i == 0)
                return;
            e = atexit_list[i - 1];
            atexit_list.erase(atexit_list.begin() + (i - 1));
        }
        e.f(e.o);
    }
}
extern "C" int __cxa_thread_atexit(void (*)(void*), void*, void*);
static int win_cxa_thread_atexit(void (*f)(void*), void *o, void *) { return __cxa_thread_atexit(f, o, nullptr); }
#ifdef LIBC_SHIM_LOADER_TLS
struct LoaderTlsModule {
    size_t module_id;
    size_t epoch;
    size_t size;
    size_t alignment;
    const void *init_ptr;
    size_t init_size;
};
extern "C" bool __loader_tls_module(size_t module_id, LoaderTlsModule *out);
struct TlsSlot {
    size_t epoch;
    void *p;
    size_t size;
};
struct TlsTable {
    std::vector<TlsSlot> v;
};
static void WINAPI tls_table_free(void *t) {
    auto *tt = (TlsTable *) t;
    for (auto &s : tt->v)
        if (s.p) {
            fprintf(stderr, "TLSFREE tid=0x%lx p=%p size=0x%llx\n", GetCurrentThreadId(), s.p, (unsigned long long) s.size);
            _aligned_free(s.p);
        }
    delete tt;
}
static void *win_tls_get_addr(void *ti) {
    static DWORD fls = FlsAlloc(tls_table_free);
    size_t mod = ((size_t *) ti)[0], off = ((size_t *) ti)[1];
    auto *t = (TlsTable *) FlsGetValue(fls);
    if (!t) {
        t = new TlsTable();
        FlsSetValue(fls, t);
    }
    LoaderTlsModule m;
    if (!__loader_tls_module(mod, &m))
        return nullptr;
    if (t->v.size() < mod)
        t->v.resize(mod, TlsSlot{0, nullptr, 0});
    TlsSlot &s = t->v[mod - 1];
    if (s.p && s.epoch != m.epoch) {
        _aligned_free(s.p);
        s.p = nullptr;
    }
    if (!s.p) {
        size_t sz = m.size ? m.size : 1;
        s.p = _aligned_malloc(sz, m.alignment < 16 ? 16 : m.alignment);
        if (!s.p)
            return nullptr;
        memset(s.p, 0, sz);
        if (m.init_size)
            memcpy(s.p, m.init_ptr, m.init_size);
        s.epoch = m.epoch;
        s.size = sz;
    }
    return (char *) s.p + off;
}
#endif
#else
extern "C" void __cxa_finalize(void * d);
#endif

#ifdef USE_BIONIC_SETJMP
extern "C" void bionic_setjmp();
extern "C" void bionic_longjmp();
#endif

uintptr_t bionic::stack_chk_guard = []() {
#if defined(_WIN32)
    return (uintptr_t) __builtin_ia32_rdtsc() * 0x9E3779B97F4A7C15ull;
#elif !defined(__APPLE__) && !defined(__FreeBSD__)
    char* buf = reinterpret_cast<char*>(getauxval(AT_RANDOM));
    uintptr_t res = 0;
    memcpy(&res, buf, sizeof(res));
    return res;
#else
    return 0;
#endif
}();

clockid_t bionic::to_host_clock_type(bionic::clock_type type) {
    switch (type) {
        case clock_type::REALTIME: return CLOCK_REALTIME;
        case clock_type::MONOTONIC: return CLOCK_MONOTONIC;
#if defined(__APPLE__) || defined(_WIN32)
        case clock_type::BOOTTIME: return CLOCK_MONOTONIC;
#else
        case clock_type::BOOTTIME: return CLOCK_BOOTTIME;
#endif
        default: handle_runtime_error("Unexpected clock type %d", (int)type);
    }
}

int bionic::to_host_mmap_flags(bionic::mmap_flags flags) {
    if (((uint32_t) flags & ~((uint32_t) mmap_flags::FIXED | (uint32_t) mmap_flags::ANON |
        (uint32_t) mmap_flags::NORESERVE | (uint32_t) mmap_flags::PRIVATE | (uint32_t) mmap_flags::SHARED |
        (uint32_t) mmap_flags::STACK | (uint32_t)mmap_flags::GROWSDOWN )) != 0)
        handle_runtime_error("Used unsupported mmap flags %d", (int)flags);

    int ret = 0;
    if ((uint32_t) flags & (uint32_t) mmap_flags::PRIVATE)
        ret |= MAP_PRIVATE;
    if ((uint32_t) flags & (uint32_t) mmap_flags::FIXED)
        ret |= MAP_FIXED;
    if ((uint32_t) flags & (uint32_t) mmap_flags::ANON)
        ret |= MAP_ANONYMOUS;
    if ((uint32_t) flags & (uint32_t) mmap_flags::SHARED)
        ret |= MAP_SHARED;
#ifdef MAP_NORESERVE
    if ((uint32_t) flags & (uint32_t) mmap_flags::NORESERVE)
        ret |= MAP_NORESERVE;
#endif
#ifdef MAP_GROWSDOWN
    if ((uint32_t) flags & (uint32_t) mmap_flags::GROWSDOWN)
        ret |= MAP_GROWSDOWN;
#endif
#ifdef MAP_STACK
    if ((uint32_t) flags & (uint32_t) mmap_flags::STACK)
        ret |= MAP_STACK;
#endif
    return ret;
}

#ifdef NOFILE
#undef NOFILE
#endif
int bionic::to_host_rlimit_resource(shim::bionic::rlimit_resource r) {
    switch (r) {
        case rlimit_resource::NOFILE: return RLIMIT_NOFILE;
        default: handle_runtime_error("Unknown rlimit resource %d", (int)r);
    }
}

void bionic::on_stack_chk_fail() {
    printf("TESTNDK STACKCHKFAIL ret=%p\n", __builtin_return_address(0));
    fflush(stdout);
    fprintf(stderr, "stack corruption has been detected\n");
    abort();
}

void shim::assert_impl(const char *file, int line, const char *msg) {
    fprintf(stderr, "assert failed: %s:%i: %s\n", file, line, msg);
    abort();
}

void shim::assert2_impl(const char *file, int line, const char *function, const char *msg) {
    fprintf(stderr, "assert failed: %s:%i %s: %s\n", file, line, function, msg);
    abort();
}

void shim::android_set_abort_message(const char *msg) {
    fprintf(stderr, "abort message: %s\n", msg);
}

size_t shim::strlen_chk(const char *str, size_t max_len) {
    auto ret = strlen(str);
    if (ret >= max_len) {
        fprintf(stderr, "strlen_chk: string longer than expected\n");
        abort();
    }
    return ret;
}

const char* shim::strchr_chk(const char* __s, int __ch, size_t __n) {
    return strchr(__s, __ch);
}

const char* shim::strrchr_chk(const char* __s, int __ch, size_t __n) {
    return strrchr(__s, __ch);
}

#ifndef __LP64__
int shim::ftruncate(int fd, bionic::off_t len) {
    return ::ftruncate(fd, (::off_t) len);
}

ssize_t shim::pread(int fd, void *buf, size_t len, bionic::off_t off) {
    return ::pread(fd, buf, len, (::off_t) off);
}

ssize_t shim::pwrite(int fd, const void *buf, size_t len, bionic::off_t off) {
    return ::pwrite(fd, buf, len, (::off_t) off);
}
#endif

static int my_clock_getres(bionic::clock_type clock, struct timespec *ts) {
    return ::clock_getres(bionic::to_host_clock_type(clock), ts);
}

#ifdef _WIN32
int shim::clock_gettime(bionic::clock_type clock, struct timespec *ts) {
    struct timespec h;
    int ret = ::clock_gettime(bionic::to_host_clock_type(clock), &h);
    int64_t *out = (int64_t *) ts;
    out[0] = (int64_t) h.tv_sec;
    out[1] = (int64_t) h.tv_nsec;
    return ret;
}
#else
int shim::clock_gettime(bionic::clock_type clock, struct timespec *ts) {
#if defined(__APPLE__) && __MAC_OS_X_VERSION_MIN_REQUIRED < 101200
    if(::clock_gettime != NULL) {
#endif
    return ::clock_gettime(bionic::to_host_clock_type(clock), ts);
#if defined(__APPLE__) && __MAC_OS_X_VERSION_MIN_REQUIRED < 101200
    } else {
        // fallback if weak symbol is nullptr < macOS 10.12
        clock_serv_t cclock;
        mach_timespec_t mts;
        if (host_get_clock_service(mach_host_self(), clock == bionic::clock_type::MONOTONIC ? SYSTEM_CLOCK : CALENDAR_CLOCK, &cclock) != KERN_SUCCESS) {
            return -1;
        }
        kern_return_t r = clock_get_time(cclock, &mts);
        mach_port_deallocate(mach_task_self(), cclock);
        if (r != KERN_SUCCESS) {
            return -1;
        }
        ts->tv_sec = mts.tv_sec;
        ts->tv_nsec = mts.tv_nsec;
        return 0;
    }
#endif
}
#endif

bionic::mallinfo shim::mallinfo() {
    return { .ordblks = 8000000, .usmblks= 8000000, .fordblks= 8000000 };
}

#ifdef _WIN32
namespace {
std::shared_mutex aligned_mtx;
std::unordered_map<void*, size_t> aligned_blocks;

bool aligned_find(void *p, size_t &size) {
    if (!p || ((uintptr_t) p & 31))
        return false;
    std::shared_lock<std::shared_mutex> l(aligned_mtx);
    auto it = aligned_blocks.find(p);
    if (it == aligned_blocks.end())
        return false;
    size = it->second;
    return true;
}
}

static int win_posix_memalign(void **out, size_t alignment, size_t size) {
    if (alignment < sizeof(void*) || (alignment & (alignment - 1)))
        return EINVAL;
    void *p = alignment <= 16 ? malloc(size ? size : 1) : _aligned_malloc(size ? size : 1, alignment);
    if (!p)
        return ENOMEM;
    if (alignment > 16) {
        std::unique_lock<std::shared_mutex> l(aligned_mtx);
        aligned_blocks[p] = size;
    }
    *out = p;
    return 0;
}

static void win_free(void *p) {
    size_t size;
    if (!aligned_find(p, size))
        return ::free(p);
    {
        std::unique_lock<std::shared_mutex> l(aligned_mtx);
        aligned_blocks.erase(p);
    }
    _aligned_free(p);
}

static void *win_realloc(void *p, size_t size) {
    size_t old;
    if (!aligned_find(p, old))
        return ::realloc(p, size);
    if (!size) {
        win_free(p);
        return nullptr;
    }
    void *q = malloc(size);
    if (!q)
        return nullptr;
    memcpy(q, p, old < size ? old : size);
    win_free(p);
    return q;
}

static size_t win_malloc_usable_size(void *p) {
    size_t size;
    if (aligned_find(p, size))
        return size;
    return p ? _msize(p) : 0;
}
#endif

void* shim::memalign(size_t alignment, size_t size) {
    void* ret;
#ifdef _WIN32
    if (win_posix_memalign(&ret, alignment < sizeof(void*) ? sizeof(void*) : alignment, size) != 0)
#else
    if (posix_memalign(&ret, alignment, size) != 0)
#endif
        return nullptr;
    return ret;
}

void *shim::mmap(void *addr, size_t length, int prot, bionic::mmap_flags flags, int fd, bionic::off_t offset) {
    return ::mmap(addr, length, prot, bionic::to_host_mmap_flags(flags), fd, (::off_t) offset);
}

void *shim::mremap(void *old_addr, size_t old_length, size_t new_length, int flags, ...) {
// TODO: Implement this someday, at least on linux
    return MAP_FAILED;
}

#ifdef _WIN32
static void *win32_mremap(void *, size_t old_length, size_t new_length, int) {
    Log::warn("Shim/Diag", "mremap %zu %zu", old_length, new_length);
    errno = ENOMEM;
    return MAP_FAILED;
}
#endif

int shim::getrusage(int who, void *usage) {
    Log::warn("Shim/Common", "getrusage is unsupported");
    return -1;
}

int shim::getrlimit(bionic::rlimit_resource res, bionic::rlimit *info) {
    ::rlimit hinfo {};
    int ret = ::getrlimit(bionic::to_host_rlimit_resource(res), &hinfo);
    info->rlim_cur = hinfo.rlim_cur;
    info->rlim_max = hinfo.rlim_max;
    return ret;
}

int shim::prctl(bionic::prctl_num opt, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5) {
#ifdef __linux__
    return ::prctl((int) opt, a2, a3, a4, a5);
#else
    switch (opt) {
        case bionic::prctl_num::SET_NAME:
#ifdef __FreeBSD__
            return ::pthread_setname_np(::pthread_self(), (const char *) a2);
#elif defined(_WIN32)
            return 0;
#else
            return ::pthread_setname_np((const char *) a2);
#endif
        default:
            Log::error("Shim/Common", "Unexpected prctl: %i", opt);
            return EINVAL;
    }
#endif
}

void* shim::__memchr_chk(const void *src, int c, size_t len, size_t src_len) {
    if (len > src_len) {
        fprintf(stderr, "detected read past buffer size");
        abort();
    }
    return const_cast<void*>(::memchr(src, c, len));
}

void* shim::__memcpy_chk(void *dst, const void *src, size_t size, size_t max_len) {
    if (size > max_len) {
        fprintf(stderr, "detected copy past buffer size");
        abort();
    }
    return ::memcpy(dst, src, size);
}

void* shim::__memmove_chk(void *dst, const void *src, size_t size, size_t max_len) {
    if (size > max_len) {
        fprintf(stderr, "detected copy past buffer size");
        abort();
    }
    return ::memmove(dst, src, size);
}

void* shim::__memset_chk(void *dst, int c, size_t size, size_t max_len) {
    if (size > max_len) {
        fprintf(stderr, "detected set past buffer size");
        abort();
    }
    return ::memset(dst, c, size);
}

int shim::__vsprintf_chk(char* dst, int flags, size_t dst_len_from_compiler, const char* format, va_list va) {
    return vsprintf(dst, format, va);
}

char* shim::__strcpy_chk(char* dst, const char* src, size_t dst_len) {
  return strcpy(dst, src);
}

char* shim::__strcat_chk(char *dst, const char *src, size_t dst_len) {
    return strcat(dst, src);
}

char* shim::__strncat_chk(char *dst, const char *src, size_t n, size_t dst_len) {
    return strncat(dst, src, n);
}

char* shim::__strncpy_chk(char* dst, const char* src, size_t len, size_t dst_len) {
  return strncpy(dst, src, len);
}

char* shim::__strncpy_chk2(char* dst, const char* src, size_t n, size_t dst_len, size_t src_len) {
    return strncpy(dst, src, n);
}

size_t shim::__strlcpy_chk(char *dst, const char *src, size_t size,
                           size_t max_len) {
  if (size > max_len) {
    fprintf(stderr, "detected copy past buffer size");
    abort();
  }
  return bionic::strlcpy(dst, src, size);
}

#ifdef _WIN32
int shim::sendfile(int out_fd, int in_fd, bionic::off_t *offset, size_t count) {
    long long saved = -1;
    long long pos = 0;
    if (offset) {
        saved = _lseeki64(in_fd, 0, SEEK_CUR);
        pos = (long long) *offset;
        if (saved < 0 || _lseeki64(in_fd, pos, SEEK_SET) < 0)
            return -1;
    }
    char buf[16384];
    size_t total = 0;
    bool failed = false;
    while (total < count) {
        size_t want = count - total;
        if (want > sizeof(buf))
            want = sizeof(buf);
        ssize_t n = shim::winfd::read(in_fd, buf, want);
        if (n < 0) {
            failed = true;
            break;
        }
        if (n == 0)
            break;
        size_t done = 0;
        while (done < (size_t) n) {
            ssize_t w = shim::winfd::write(out_fd, buf + done, (size_t) n - done);
            if (w <= 0) {
                failed = true;
                break;
            }
            done += (size_t) w;
        }
        total += done;
        if (failed)
            break;
    }
    if (offset) {
        *offset = (bionic::off_t) (pos + (long long) total);
        _lseeki64(in_fd, saved, SEEK_SET);
    }
    if (failed && total == 0)
        return -1;
    return (int) total;
}
#else
int shim::sendfile(int src, int dst, bionic::off_t *offset, size_t count) {
    off_t c = offset ? (off_t)offset : 0;
#ifdef __APPLE__
    struct stat st;
    if (fstat(dst, &st) < 0)
        return -1;

    off_t remaining = st.st_size - c;

    off_t len;
    if (count == (size_t)-1) {
        len = remaining;  // send all remaining bytes
    } else {
        len = (off_t)count;
        if (len > remaining)
            len = remaining;
    }
    auto ret = ::sendfile(dst, src, c, &len, nullptr, 0);
    // append the written count
    c += len;
#elif defined(__FreeBSD__)
    auto ret = ::sendfile(src, dst, c, count, nullptr, 0, 0);
#else
    auto ret = ::sendfile(src, dst, offset ? &c : nullptr, count);
#endif
    if(offset) {
        *offset = (bionic::off_t)c;
    }
    return ret;
}
#endif

size_t shim::ctype_get_mb_cur_max() {
    return MB_CUR_MAX;
}

int shim::gettimeofday(bionic::timeval *tv, void *p) {
    if (p)
        handle_runtime_error("gettimeofday adtimezone is not supported");
    timeval htv {};
    int ret = ::gettimeofday(&htv, nullptr);
    tv->tv_sec = htv.tv_sec;
    tv->tv_usec = htv.tv_usec;
    return ret;
}

ssize_t shim::__read_chk(int fd, void *buf, size_t count, size_t buf_size) {
#ifdef _WIN32
    return winfd::read(fd, buf, count);
#else
    return read(fd, buf, count);
#endif
}

ssize_t shim::__recvfrom_chk(int socket, void* buf, size_t len, size_t buf_size,
                       int flags, sockaddr* src_addr, socklen_t* addrlen) {
  return recvfrom(socket, (char*)buf, len, flags, src_addr, addrlen);
}

ssize_t shim::__sendto_chk(int socket, const void* buf, size_t len, size_t buflen,
                     int flags, const struct sockaddr* dest_addr,
                     socklen_t addrlen) {
  return sendto(socket, (const char*)buf, len, flags, dest_addr, addrlen);
}

ssize_t shim::__write_chk(int fd, const void* buf, size_t count, size_t buf_size) {
  return write(fd, buf, count);
}

#ifdef __APPLE__
int shim::fdatasync(int fildes) {
    return ::fcntl(fildes, F_FULLFSYNC);
}
#endif
#if defined(__APPLE__) || defined(__FreeBSD__)
int shim::__cmsg_nxthdr() {
    return 0;
}
#endif

int shim::gettid() {
#ifdef __APPLE__
    uint64_t tid;
    pthread_threadid_np(NULL, &tid);
    return (long&)tid;
#elif defined(_WIN32)
    return GetCurrentThreadId();
#elif defined(SYS_gettid)
    return syscall(SYS_gettid);
#elif defined(SYS_thr_self)
    return syscall(SYS_thr_self);
#else
    return pthread_getthreadid_np();
#endif
}

ssize_t shim::getrandom(void *buf, size_t len, unsigned int flags) {
#ifdef __linux__
        return (ssize_t)syscall(SYS_getrandom, buf, len, flags);
#elif defined(_WIN32)
        // TODO Implement if needed
        // this insecure stub works for Minecraft
        return (ssize_t)len;
#else
        // TODO do we need look at flags?
        // Should work for bsd and macOS
        ::arc4random_buf(buf, len);
        return (ssize_t)len;
#endif
}

int64_t shim::fakesyscall(int64_t sysno, ...) {
    if (sysno == FAKE_SYS_gettid) {
        return shim::gettid();
    } else if (sysno == FAKE_SYS_getrandom) {
        va_list l;
        va_start(l, sysno);
        auto buf = va_arg(l, char*);
        auto len = va_arg(l, size_t);
        auto flags = va_arg(l, unsigned int);
        long res = (long)shim::getrandom(buf, len, flags);
        va_end(l);
        return res;
    }
#if defined(_WIN32) && defined(__x86_64__)
    {
        va_list l;
        va_start(l, sysno);
        uint64_t a1 = 0, a2 = 0, a3 = 0, a4 = 0, a5 = 0, a6 = 0;
        bool ok = true;
        switch (sysno) {
            case 39:
                break;
            case 3:
            case 11:
                a1 = va_arg(l, uint64_t);
                break;
            case 4:
            case 5:
            case 6:
            case 21:
            case 96:
            case 138:
            case 228:
                a1 = va_arg(l, uint64_t);
                a2 = va_arg(l, uint64_t);
                break;
            case 0:
            case 1:
            case 2:
            case 8:
            case 10:
            case 72:
            case 217:
                a1 = va_arg(l, uint64_t);
                a2 = va_arg(l, uint64_t);
                a3 = va_arg(l, uint64_t);
                break;
            case 257:
            case 262:
            case 269:
                a1 = va_arg(l, uint64_t);
                a2 = va_arg(l, uint64_t);
                a3 = va_arg(l, uint64_t);
                a4 = va_arg(l, uint64_t);
                break;
            case 9:
                a1 = va_arg(l, uint64_t);
                a2 = va_arg(l, uint64_t);
                a3 = va_arg(l, uint64_t);
                a4 = va_arg(l, uint64_t);
                a5 = va_arg(l, uint64_t);
                a6 = va_arg(l, uint64_t);
                break;
            default:
                ok = false;
                break;
        }
        va_end(l);
        if (ok) {
            int64_t r = mcpelauncher_raw_syscall(sysno, a1, a2, a3, a4, a5, a6);
            if (r < 0 && r > -4096) {
                bionic::set_errno((int) -r);
                return -1;
            }
            return r;
        }
    }
#endif
    Log::warn("Shim/Common", "unsupported syscall %lld", (long long)sysno);
    bionic::set_errno(38);
    return -1;
}

int shim::unlinkat(int dirfd, const char *pathname, int flags) {
    int ret = ::unlinkat(dirfd, iorewrite0(pathname).data(), flags);
    bionic::update_errno();
    return ret;
}

int shim::isnan(double d) {
	return std::isnan(d);
}

void shim::arc4random_buf(void* buf, size_t len) {
#ifdef HAS_ARC4RANDOM_BUF
    ::arc4random_buf(buf, len);
#else
    // Using SYS_getrandom is a bit complex since it can be interrupted
    // or not supported. Even if we used SYS_getrandom, we would have to
    // fall back to an alternative strategy or error out if it failed.
    // Instead rely on std::random_device to fill buf, allowing
    // std::random_device to handle the complex stuff.
    std::random_device get_rand;
    while(len > 0) {
        unsigned int u = get_rand();
        size_t n = std::min(len, sizeof(unsigned int));
        ::memcpy(buf, &u, n);
        buf = (uint8_t*)buf + n;
        len -= n;
    }
#endif
}

uint32_t shim::arc4random() {
    uint32_t u;
    shim::arc4random_buf(&u, sizeof(u));
    return u;
}

void shim::add_common_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"__errno", bionic::get_errno},
        {"__set_errno", bionic::set_errno},

        {"__stack_chk_fail", &bionic::on_stack_chk_fail},
        {"__stack_chk_guard", &bionic::stack_chk_guard},

        {"__assert", assert_impl},
        {"__assert2", assert2_impl},

        {"android_set_abort_message", android_set_abort_message},

#ifdef _WIN32
        {"__cxa_atexit", win_cxa_atexit},
        {"__cxa_finalize", win_cxa_finalize},
        {"__cxa_thread_atexit", win_cxa_thread_atexit},
        {"__cxa_thread_atexit_impl", win_cxa_thread_atexit},
#ifdef LIBC_SHIM_LOADER_TLS
        {"__tls_get_addr", win_tls_get_addr},
#endif
#else
        {"__cxa_atexit", ::__cxa_atexit},
        {"__cxa_finalize", ::__cxa_finalize},
#endif

        {"setpriority", setpriority}
    });
}

void shim::add_stdlib_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"abort", ::abort},
        {"atexit", atexit},
        {"exit", exit},
        {"_Exit", _Exit},

        {"system", system},

        {"getenv", getenv},
        {"putenv", WithErrnoUpdate(putenv)},
        {"setenv", WithErrnoUpdate(setenv)},
        {"unsetenv", WithErrnoUpdate(unsetenv)},


        {"random", random},
        {"srandom", srandom},
        {"initstate", initstate},
        {"setstate", WithErrnoUpdate(setstate)},

        {"rand", rand},
        {"srand", srand},
        {"rand_r", rand_r},
        {"drand48", drand48},
        {"erand48", erand48},
        {"lrand48", lrand48},
        {"nrand48", nrand48},
        {"mrand48", mrand48},
        {"jrand48", jrand48},
        {"srand48", srand48},
        {"seed48", seed48},
        {"lcong48", lcong48},

#if defined(__arm__) && defined(__linux__)
        { "isnanf", ARMHFREWRITE(isnanf) },
#endif
        { "isnan", ARMHFREWRITE(isnan) },

        {"atof", ARMHFREWRITE(atof)},
        {"atoi", atoi},
#ifdef _WIN32
        {"atol", ::atoll},
#else
        {"atol", atol},
#endif
        {"atoll", atoll},
        {"strtod", ARMHFREWRITE(WithErrnoUpdate(strtod))},
        {"strtof", ARMHFREWRITE(WithErrnoUpdate(strtof))},
        {"strtold", ARMHFREWRITE(WithErrnoUpdate(strtold))},
#ifdef _WIN32
        {"strtol", WithErrnoUpdate(::strtoll)},
        {"strtoul", WithErrnoUpdate(::strtoull)},
#else
        {"strtol", WithErrnoUpdate(strtol)},
        {"strtoul", WithErrnoUpdate(strtoul)},
#endif
        {"strtoul_l", WithErrnoUpdate(strtoul_l)},
        {"strtoq", WithErrnoUpdate(strtoq)},
        {"strtouq", WithErrnoUpdate(strtouq)},
        {"strtoll", WithErrnoUpdate(strtoll)},
        {"strtoll_l", WithErrnoUpdate(strtoll_l)},
        {"strtoull", WithErrnoUpdate(strtoull)},
        {"strtoull_l", WithErrnoUpdate(strtoull_l)},
        {"strtof_l", ARMHFREWRITE(WithErrnoUpdate(strtof_l))},
        {"strtold_l", ARMHFREWRITE(WithErrnoUpdate(strtold_l))},
        {"strtoumax", WithErrnoUpdate(strtoumax)},
        {"strtoimax", WithErrnoUpdate(strtoimax)},

        {"realpath", realpath},
        {"bsearch", bsearch},
        {"qsort", qsort},
#ifdef _WIN32
        {"mblen", w32::mblen},
        {"mbtowc", w32::mbtowc},
        {"wctomb", w32::wctomb},
        {"mbstowcs", w32::mbstowcs},
        {"wcstombs", w32::wcstombs},
        {"wcsrtombs", w32::wcsrtombs}
#else
        {"mblen", mblen},
        {"mbtowc", mbtowc},
        {"wctomb", wctomb},
        {"mbstowcs", mbstowcs},
        {"wcstombs", wcstombs},
        {"wcsrtombs", wcsrtombs}
#endif
    });
}

void shim::add_malloc_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"malloc", ::malloc},
#ifdef __APPLE__
        {"malloc_usable_size", ::malloc_size},
#else
#ifdef _WIN32
        {"malloc_usable_size", win_malloc_usable_size},
#else
        {"malloc_usable_size", ::malloc_usable_size},
#endif
#endif
        {"mallinfo", mallinfo},
#ifdef _WIN32
        {"free", win_free},
#else
        {"free", ::free},
#endif
        {"calloc", ::calloc},
#ifdef _WIN32
        {"realloc", win_realloc},
#else
        {"realloc", ::realloc},
#endif
        {"valloc", ::valloc},
        {"memalign", memalign},
#ifdef _WIN32
        {"posix_memalign", win_posix_memalign},
#else
        {"posix_memalign", ::posix_memalign},
#endif
        {"_Znwj", (void *(*)(size_t)) ::operator new},
        {"_ZdlPv", (void (*)(void *)) ::operator delete},
    });
}

void shim::add_ctype_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"_tolower_tab_", &_tolower_tab_},
        {"_toupper_tab_", &_toupper_tab_},
        {"_ctype_", &_ctype_},
        {"isalnum", isalnum},
        {"isalpha", isalpha},
        {"isblank", isblank},
        {"iscntrl", iscntrl},
        {"isdigit", isdigit},
        {"isgraph", isgraph},
        {"islower", islower},
        {"isprint", isprint},
        {"ispunct", ispunct},
        {"isspace", isspace},
        {"isupper", isupper},
        {"isxdigit", isxdigit},
        {"isascii", isascii},
        {"isxdigit_l", ::isxdigit_l},
        {"isdigit_l", ::isxdigit_l},

        {"tolower", ::tolower},
        {"toupper", ::toupper},

        {"__ctype_get_mb_cur_max", ctype_get_mb_cur_max}
    });
}

void shim::add_math_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
#if defined(__i386__) || defined(__arm__)
        {"__umoddi3", __umoddi3},
        {"__udivdi3", __udivdi3},
        {"__divdi3", __divdi3},
#endif
        {"ldexp", ARMHFREWRITE(((double(&)(double, int)) ::ldexp))},
    });
}

void shim::add_time_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
#ifndef _WIN32
    // Europe/Dublin xal sdk problem, clear out region
    tm t;
    time_t cur = time(nullptr);
    localtime_r(&cur, &t);
    std::chrono::seconds s(t.tm_gmtoff >= 0 ? t.tm_gmtoff : -t.tm_gmtoff);
    auto m = std::chrono::duration_cast<std::chrono::minutes>(s);
    s -= m;
    auto h = std::chrono::duration_cast<std::chrono::hours>(m);
    m -= h;
    static char buf[20] = { '\0' };
    sprintf(buf, "<%.5s>%c%02d:%02d:%02d", t.tm_zone, t.tm_gmtoff > 0 ? '-' : '+', (int)h.count(), (int)m.count(), (int)s.count());
    setenv("TZ", buf, true);

    tzset();
    localtime_r(&cur, &t);
#endif

    list.insert(list.end(), {
        /* sys/time.h */
        {"gettimeofday", gettimeofday},

        /* time.h */
        {"clock", ::clock},
        {"time", ::time},
        {"difftime", ::difftime},
#ifdef _WIN32
        {"mktime", wintm::mktime},
        {"timegm", wintm::timegm},
        {"strftime", wintm::strftime},
        {"strptime", ::strptime},
        {"strftime_l", wintm::strftime_l},
        {"strptime_l", ::strptime_l},
        {"gmtime", wintm::gmtime},
        {"gmtime_r", wintm::gmtime_r},
        {"localtime", wintm::localtime},
        {"localtime_r", wintm::localtime_r},
        {"asctime", wintm::asctime},
        {"ctime", ::ctime},
        {"asctime_r", wintm::asctime_r},
        {"ctime_r", ::ctime_r},
#else
        {"mktime", ::mktime},
        {"strftime", ::strftime},
        {"strptime", ::strptime},
        {"strftime_l", ::strftime_l},
        {"strptime_l", ::strptime_l},
        {"gmtime", ::gmtime},
        {"gmtime_r", ::gmtime_r},
        {"localtime", ::localtime},
        {"localtime_r", ::localtime_r},
        {"asctime", ::asctime},
        {"ctime", ::ctime},
        {"asctime_r", ::asctime_r},
        {"ctime_r", ::ctime_r},
#endif
        {"tzname", ::tzname},
        {"tzset", ::tzset},
#ifndef HAS_ARC4RANDOM_BUF
        {"arc4random_buf", shim::arc4random_buf},
#else
        {"arc4random_buf", ::arc4random_buf},
#endif
#ifndef __FreeBSD__
        {"daylight", &::daylight},
#endif
        {"timezone", &::timezone},
        {"nanosleep", ::nanosleep},
        {"clock_gettime", clock_gettime},
        {"clock_getres", (void*)my_clock_getres},
    });
}

void shim::add_wait_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"waitpid", ::waitpid},
    });
}

void shim::add_sched_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"sched_yield", ::sched_yield},
        {"sched_setaffinity", sched_setaffinity},
        {"sched_getaffinity", sched_getaffinity},
    });
}

void shim::add_fnmatch_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"fnmatch", ::fnmatch},
    });

}

static off_t _lseek64(int fd, off_t off, int dir) {
    return ::lseek(fd, off, dir);
}

static void stub() {
    abort();
}

void shim::add_unistd_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"access", WithErrnoUpdate(IOREWRITE1(::access))},
        {"lseek", WithErrnoUpdate(::lseek)},
        {"lseek64", WithErrnoUpdate(::_lseek64)},
#ifdef _WIN32
        {"close", WithErrnoUpdate(winfd::close)},
        {"read", WithErrnoUpdate(winfd::read)},
#else
        {"close", WithErrnoUpdate(::close)},
        {"read", WithErrnoUpdate(::read)},
#endif
        {"__pread_chk", abort},
        {"__pread64_chk", abort},
        {"__read_chk", __read_chk},
        {"__write_chk", __write_chk},
        {"__recvfrom_chk", __recvfrom_chk},
        {"__sendto_chk", __sendto_chk},
#ifdef _WIN32
        {"write", WithErrnoUpdate(winfd::write)},
#else
        {"write", WithErrnoUpdate(::write)},
#endif
        {"pipe", WithErrnoUpdate(::pipe)},
        {"alarm", WithErrnoUpdate(::alarm)},
        {"sleep", WithErrnoUpdate(::sleep)},
        {"usleep", WithErrnoUpdate(::usleep)},
        {"pause", WithErrnoUpdate(::pause)},
        {"chown", WithErrnoUpdate(IOREWRITE1(::chown))},
        {"fchown", WithErrnoUpdate(::fchown)},
        {"lchown", WithErrnoUpdate(IOREWRITE1(::lchown))},
        {"chdir", WithErrnoUpdate(IOREWRITE1(::chdir))},
        {"fchdir", WithErrnoUpdate(::fchdir)},
        {"getcwd", WithErrnoUpdate(::getcwd)},
        {"dup", WithErrnoUpdate(::dup)},
        {"dup2", WithErrnoUpdate(::dup2)},
        {"execv", WithErrnoUpdate(::execv)},
        {"execle", ::execle},
        {"execl", ::execl},
        {"execvp", ::execvp},
        {"execlp", ::execlp},
        {"nice", WithErrnoUpdate(::nice)},
        {"_exit", ::_exit},
        {"getchar", getchar},
        {"getuid", WithErrnoUpdate(::getuid)},
        {"getpid", WithErrnoUpdate(::getpid)},
        {"getgid", WithErrnoUpdate(::getgid)},
        {"getppid", WithErrnoUpdate(::getppid)},
        {"getpgrp", WithErrnoUpdate(::getpgrp)},
        {"geteuid", WithErrnoUpdate(::geteuid)},
        {"getegid", WithErrnoUpdate(::getegid)},
        {"fork", WithErrnoUpdate(::fork)},
        {"vfork", WithErrnoUpdate(::vfork)},
        {"isatty", WithErrnoUpdate(::isatty)},
        {"link", WithErrnoUpdate(IOREWRITE2(::link))},
        {"symlink", WithErrnoUpdate(IOREWRITE2(::symlink))},
        {"readlink", WithErrnoUpdate(::readlink)},
        {"unlink", WithErrnoUpdate(IOREWRITE1(::unlink))},
        {"unlinkat", unlinkat},
        {"rmdir", WithErrnoUpdate(IOREWRITE1(::rmdir))},
        {"gethostname", WithErrnoUpdate(::gethostname)},
        {"fsync", WithErrnoUpdate(::fsync)},
        {"sync", WithErrnoUpdate(::sync)},
        {"getpagesize", ::getpagesize},
        {"getdtablesize", ::getdtablesize},
#if LIBC_SHIM_DEFINE_VARIADIC || defined(_WIN32)
        {"syscall", fakesyscall},
#endif
#ifdef _WIN32
        {"mcpelauncher_raw_syscall", mcpelauncher_raw_syscall},
        {"mcpelauncher_on_library_loaded", (void*) &mcpelauncher_on_library_loaded},
#endif
        {"getrandom", getrandom},
        {"gettid", gettid},
        {"sched_get_priority_min", sched_get_priority_min},
        {"sched_get_priority_max", sched_get_priority_max},
        {"lockf", WithErrnoUpdate(::lockf)},
        {"swab", ::swab},
        {"pathconf", ::pathconf},
        {"truncate", ::truncate},
        {"fdatasync", WithErrnoUpdate(fdatasync)},

        /* Use our impl or fallback to system */
        {"ftruncate", WithErrnoUpdate(ftruncate)},
        {"pread", WithErrnoUpdate(pread)},
        {"pwrite", WithErrnoUpdate(pwrite)},
        {"__system_property_foreach", (void*)+[]() -> int {
            Log::warn("Shim/Diag", "__system_property_foreach");
            return 0;
        }},
        {"fputwc", (void*)stub},
        {"__system_property_read", (void*)+[]() -> int {
            Log::warn("Shim/Diag", "__system_property_read");
            return 0;
        }},
        {"abs", (void*)llabs},
        {"utimes", (void*)stub},
        {"__strrchr_chk", (void*)stub},
        {"pthread_sigmask", (void*)stub},
        {"ldiv", (void*)ldiv},
    });
}

void shim::add_signal_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        // Stub this binding until https://github.com/minecraft-linux/libc-shim/issues/9 is resolved, the current implementation currupts the stack
        // {"signal", ::signal},
        // {"bsd_signal", ::signal},
        // {"kill", ::kill},
        // {"killpg", ::killpg},
        {"signal", +[](int __sig, void* __handler) -> void* {
            return nullptr;
        }},
        {"bsd_signal", +[](int __sig, void* __handler) -> void* {
            return nullptr;
        }},
        {"kill", +[](int __pid, int __sig) -> int {
            return 0;
        }},
        {"killpg", +[](int __pid, int __sig) -> int {
            return 0;
        }},
        {"raise", ::raise},
        // {"sigaction", ::sigaction},
        // {"sigprocmask", ::sigprocmask},
        // {"sigemptyset", ::sigemptyset},
        // {"sigaddset", ::sigaddset}
        {"sigaction", +[](int __sig, const void * __act, void * __oact) -> int {
            return 0;
        }},
        {"sigprocmask", +[](int __how, const void * __set, void * __oset) -> int {
            return 0;
        }},
        {"sigemptyset", +[](void*) -> int {
            return 0;
        }},
        {"sigfillset", +[](void*) -> int {
            return 0;
        }},
        {"sigaddset", +[](void *__set, int __signo) -> int {
            return 0;
        }},
        {"sigdelset", +[](void *__set, int __signo) -> int {
            return 0;
        }},
        {"sigdelset", +[](void *__set, int __signo) -> int {
            return 0;
        }},
        {"sigismember", +[](const void *__set, int __signo) -> int {
            return 0;
        }},
        {"strsignal", ::strsignal},
        {"setegid", ::setegid},
        {"seteuid", ::seteuid},
        {"setgid", ::setgid},
        {"setregid", ::setregid},
        {"setresgid", +[](gid_t rgid, gid_t egid, gid_t sgid) -> int {
            return 0;
        }},
        {"setresuid", +[](uid_t ruid, uid_t euid, uid_t suid) -> int {
            return 0;
        }},
        {"setuid", ::setuid},
        {"setreuid", ::setreuid},
        {"setgroups", ::setgroups},
#if 0
        {"res_init", ::res_init},
        {"res_close", ::res_close},
        {"res_search", ::res_search},
        {"res_isourserver", ::res_isourserver},
        {"res_mkquery", ::res_mkquery},
        {"res_query", ::res_query},
        {"res_querydomain", ::res_querydomain},
        {"res_send", ::res_send},
#ifdef __APPLE__
        {"res_sendsigned", ::res_sendsigned},
#endif
#endif
    });
}

extern char **environ;

void shim::add_string_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        /* string.h */
        {"memccpy", ::memccpy},
        // all static variables must be bound by & ref see stdio.cpp __sF
        {"environ", (void*) &environ},
        {"memchr", (void *(*)(void *, int, size_t)) ::memchr},
        {"__memchr_chk", __memchr_chk},
        {"memcmp", (int (*)(const void *, const void *, size_t)) ::memcmp},
        {"memcpy", ::memcpy},
        {"__memcpy_chk", __memcpy_chk},
        {"memmove", ::memmove},
        {"__memmove_chk", __memmove_chk},
        {"memset", ::memset},
        {"__memset_chk", ::__memset_chk},
        {"memmem", ::memmem},
#if LIBC_SHIM_DEFINE_VARIADIC
        {"__vsprintf_chk", __vsprintf_chk},
#endif
        {"strchr", (char *(*)(char *, int)) ::strchr},
        {"strrchr", (char *(*)(char *, int)) ::strrchr},
        {"strlen", ::strlen},
        {"__strlen_chk", strlen_chk},
        {"__strchr_chk", strchr_chk},
        {"__strrchr_chk", strrchr_chk},
        {"strcmp", ::strcmp},
        {"strcpy", ::strcpy},
        {"__strcpy_chk", __strcpy_chk},
        {"strcat", ::strcat},
        {"strdup", ::strdup},
        {"strstr", (char *(*)(char *, const char *)) ::strstr},
        {"strtok", ::strtok},
        {"strtok_r", ::strtok_r},
        {"strerror", strerror},
        {"strerror_r", strerror_r},
        // old implementation was invalid
        {"__gnu_strerror_r", abort},
        {"strnlen", ::strnlen},
        {"strncat", ::strncat},
        {"strndup", ::strndup},
        {"strncmp", ::strncmp},
        {"strncpy", ::strncpy},
        {"__strcat_chk", __strcat_chk},
        {"__strncat_chk", __strncat_chk},
        {"__strncpy_chk", __strncpy_chk},
        {"__strncpy_chk2", __strncpy_chk2},
		{"__strlcpy_chk", __strlcpy_chk},
        {"strlcpy", bionic::strlcpy},
        {"strcspn", ::strcspn},
        {"strpbrk", (char *(*)(char *, const char *)) ::strpbrk},
        {"strsep", ::strsep},
        {"strspn", ::strspn},
        {"strsignal", ::strsignal},
        {"strcoll", ::strcoll},
        {"strxfrm", ::strxfrm},
        {"strcoll_l", ::strcoll_l},
        {"strxfrm_l", ::strxfrm_l},
        {"islower_l", ::islower_l},
        {"isupper_l", ::isupper_l},
        {"tolower_l", ::tolower_l},
        {"toupper_l", ::toupper_l},

        /* strings.h */
        {"bcmp", ::bcmp},
        {"bcopy", ::bcopy},
        {"bzero", ::bzero},
        {"ffs", ::ffs},
        {"index", ::index},
        {"rindex", ::rindex},
        {"strcasecmp", ::strcasecmp},
        {"strncasecmp", ::strncasecmp},
    });
}

void shim::add_socket_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        /* socket.h */
        {"sendfile", sendfile},
        {"__cmsg_nxthdr", __cmsg_nxthdr},
    });
}

void shim::add_wchar_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
#ifdef _WIN32
    list.insert(list.end(), {
        {"wcscat", w32::wcscat},
        {"wcscpy", w32::wcscpy},
        {"wcsncpy", w32::wcsncpy},
        {"wcscmp", w32::wcscmp},
        {"wcslen", w32::wcslen},
        {"wctob", w32::wctob},
        {"btowc", w32::btowc},
        {"wmemchr", w32::wmemchr},
        {"wmemcmp", w32::wmemcmp},
        {"wmemcpy", w32::wmemcpy},
        {"wmemset", w32::wmemset},
        {"wmemmove", w32::wmemmove},
        {"wcrtomb", w32::wcrtomb},
        {"mbrtowc", w32::mbrtowc},
        {"wcscoll", w32::wcscoll},
        {"wcsxfrm", w32::wcsxfrm},
        {"wcsftime", w32::wcsftime},
        {"mbsrtowcs", w32::mbsrtowcs},
        {"mbsnrtowcs", w32::mbsnrtowcs},
        {"wcsnrtombs", w32::wcsnrtombs},
        {"mbrlen", w32::mbrlen},
        {"wcstol", w32::wcstoll},
        {"wcstoul", w32::wcstoull},
        {"wcstoll", w32::wcstoll},
        {"wcstoull", w32::wcstoull},
        {"wcstof", w32::wcstof},
        {"wcstod", w32::wcstod},
        {"wcstold", w32::wcstold},
        {"swprintf", abi::va_wrap(winva::vswprintf)},
        {"wcscoll_l", w32::wcscoll_l},
        {"wcsxfrm_l", w32::wcsxfrm_l},
        {"wctype", w32::wctype},
        {"iswctype", w32::iswctype},
        {"towlower", w32::towlower},
        {"towlower_l", w32::towlower_l},
        {"towupper", w32::towupper},
        {"towupper_l", w32::towupper_l},
        {"iswspace", w32::iswspace},
        {"iswspace_l", w32::iswspace_l},
        {"iswlower", w32::iswlower},
        {"iswlower_l", w32::iswlower_l},
        {"iswprint", w32::iswprint},
        {"iswprint_l", w32::iswprint_l},
        {"iswblank", w32::iswblank},
        {"iswblank_l", w32::iswblank_l},
        {"iswcntrl", w32::iswcntrl},
        {"iswcntrl_l", w32::iswcntrl_l},
        {"iswupper", w32::iswupper},
        {"iswupper_l", w32::iswupper_l},
        {"iswalpha", w32::iswalpha},
        {"iswalpha_l", w32::iswalpha_l},
        {"iswdigit", w32::iswdigit},
        {"iswdigit_l", w32::iswdigit_l},
        {"iswpunct", w32::iswpunct},
        {"iswpunct_l", w32::iswpunct_l},
        {"iswxdigit", w32::iswxdigit},
        {"iswxdigit_l", w32::iswxdigit_l},
    });
#else
    list.insert(list.end(), {
        /* wchar.h */
        {"wcscat", ::wcscat},
        {"wcscpy", ::wcscpy},
        {"wcsncpy", ::wcsncpy},
        {"wcscmp", ::wcscmp},
        {"wcslen", ::wcslen},
        {"wctob", ::wctob},
        {"btowc", ::btowc},
        {"wmemchr", (wchar_t *(*)(wchar_t *, wchar_t, size_t)) ::wmemchr},
        {"wmemcmp", ::wmemcmp},
        {"wmemcpy", ::wmemcpy},
        {"wmemset", ::wmemset},
        {"wmemmove", ::wmemmove},
        {"wcrtomb", ::wcrtomb},
        {"mbrtowc", ::mbrtowc},
        {"wcscoll", ::wcscoll},
        {"wcsxfrm", ::wcsxfrm},
        {"wcsftime", ::wcsftime},
        {"mbsrtowcs", ::mbsrtowcs},
        {"mbsnrtowcs", ::mbsnrtowcs},
        {"wcsnrtombs", ::wcsnrtombs},
        {"mbrlen", mbrlen},
#ifdef _WIN32
        {"wcstol", wcstoll},
        {"wcstoul", wcstoull},
#else
        {"wcstol", wcstol},
        {"wcstoul", wcstoul},
#endif
        {"wcstoll", wcstoll},
        {"wcstoull", wcstoull},
        {"wcstof", wcstof},
        {"wcstod", wcstod},
        {"wcstold", wcstold},
#if LIBC_SHIM_DEFINE_VARIADIC
        {"swprintf", swprintf},
#endif
        {"wcscoll_l", ::wcscoll_l},
        {"wcsxfrm_l", ::wcsxfrm_l},

        /* wctype.h */
        {"wctype", ::wctype},
        {"iswspace", ::iswspace},
        {"iswctype", ::iswctype},
        {"towlower", ::towlower},
        {"towlower_l", ::towlower_l},
        {"towupper", ::towupper},
        {"towupper_l", ::towupper_l},

        {"iswlower",  iswlower},
        {"iswlower_l",  ::iswlower_l},
        {"iswprint",  iswprint},
        {"iswprint_l",  ::iswprint_l},
        {"iswblank",  iswblank},
        {"iswblank_l",  ::iswblank_l},
        {"iswcntrl",  iswcntrl},
        {"iswcntrl_l",  ::iswcntrl_l},
        {"iswupper",  iswupper},
        {"iswupper_l",  ::iswupper_l},
        {"iswalpha",  iswalpha},
        {"iswalpha_l",  ::iswalpha_l},
        {"iswdigit",  iswdigit},
        {"iswdigit_l",  ::iswdigit_l},
        {"iswpunct",  iswpunct},
        {"iswpunct_l",  ::iswpunct_l},
        {"iswxdigit", iswxdigit},
        {"iswxdigit_l", ::iswxdigit_l},
        {"iswspace_l", ::iswspace_l},
    });
#endif
}

void shim::add_mman_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        /* sys/mman.h */
        {"mmap", WithErrnoUpdate(mmap)},
        {"munmap", WithErrnoUpdate(::munmap)},
        {"mprotect", WithErrnoUpdate(::mprotect)},
        {"madvise", WithErrnoUpdate(::madvise)},
        {"msync", WithErrnoUpdate(::msync)},
        {"mlock", WithErrnoUpdate(::mlock)},
        {"munlock", WithErrnoUpdate(::munlock)},
#ifdef _WIN32
        {"mremap", WithErrnoUpdate(win32_mremap)},
#elif LIBC_SHIM_DEFINE_VARIADIC
        {"mremap", mremap},
#endif
    });
}

void shim::add_resource_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        /* sys/resource.h */
        {"getrusage", WithErrnoUpdate(getrusage)},
        {"getpriority", WithErrnoUpdate(getpriority)},
        {"getrlimit", WithErrnoUpdate(getrlimit)}
    });
}

void shim::add_prctl_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.push_back({"prctl", WithErrnoUpdate(prctl)});
}

void shim::add_locale_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"newlocale", newlocale},
        {"uselocale", uselocale},
        {"freelocale", freelocale},
        {"setlocale", setlocale},
        {"localeconv", localeconv}
    });
}

void shim::add_setjmp_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
#if defined(_WIN32)
        {"setjmp", (void*) shim::abi::shim_sysv_setjmp},
        {"_setjmp", (void*) shim::abi::shim_sysv_setjmp},
        {"sigsetjmp", (void*) shim::abi::shim_sysv_setjmp},
        {"__sigsetjmp", (void*) shim::abi::shim_sysv_setjmp},
        {"longjmp", (void*) shim::abi::shim_sysv_longjmp},
        {"_longjmp", (void*) shim::abi::shim_sysv_longjmp},
        {"siglongjmp", (void*) shim::abi::shim_sysv_longjmp},
#elif defined(USE_BIONIC_SETJMP)
        {"setjmp", bionic_setjmp},
        {"longjmp", bionic_longjmp},
#else
        {"setjmp", _setjmp},
        {"longjmp", longjmp},
#endif
#ifdef __arm__
// Needed for Minecraft armv7
        {"sigsetjmp", __sigsetjmp},
        {"siglongjmp", siglongjmp},
#endif
    });
}

void shim::add_misc_shimmed_symbols(std::vector<shim::shimmed_symbol> &list) {
    list.insert(list.end(), {
        {"uname", uname}, // TODO: This may be wrong?

        {"utime", utime},

        {"writev", writev},

        {"openlog", openlog},
        {"closelog", closelog},
        {"syslog", syslog},
#ifndef HAS_ARC4RANDOM_BUF
        {"arc4random", shim::arc4random},
#else
        {"arc4random", ::arc4random},
#endif
    });
}

std::vector<shimmed_symbol> shim::get_shimmed_symbols() {
    std::vector<shimmed_symbol> ret;
    add_common_shimmed_symbols(ret);
    add_stdlib_shimmed_symbols(ret);
    add_malloc_shimmed_symbols(ret);
    add_ctype_shimmed_symbols(ret);
    add_math_shimmed_symbols(ret);
    add_time_shimmed_symbols(ret);
    add_wait_shimmed_symbols(ret);
    add_sched_shimmed_symbols(ret);
    add_unistd_shimmed_symbols(ret);
    add_signal_shimmed_symbols(ret);
    add_string_shimmed_symbols(ret);
    add_wchar_shimmed_symbols(ret);
    add_pthread_shimmed_symbols(ret);
    add_sem_shimmed_symbols(ret);
    add_network_shimmed_symbols(ret);
    add_dirent_shimmed_symbols(ret);
    add_stat_shimmed_symbols(ret);
    add_cstdio_shimmed_symbols(ret);
    add_mman_shimmed_symbols(ret);
    add_resource_shimmed_symbols(ret);
    add_prctl_shimmed_symbols(ret);
    add_locale_shimmed_symbols(ret);
    add_setjmp_shimmed_symbols(ret);
    add_ioctl_shimmed_symbols(ret);
    add_fcntl_shimmed_symbols(ret);
    add_poll_select_shimmed_symbols(ret);
    add_epoll_shimmed_symbols(ret);
    add_misc_shimmed_symbols(ret);
    add_sysconf_shimmed_symbols(ret);
    add_system_properties_shimmed_symbols(ret);
    add_eventfd_shimmed_symbols(ret);
    add_fnmatch_shimmed_symbols(ret);
    add_socket_shimmed_symbols(ret);
    add_statvfs_shimmed_symbols(ret);
    return ret;
}
