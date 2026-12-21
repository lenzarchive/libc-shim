#pragma once
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOMINMAX
#include <windows.h>
#include <io.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <sys/types.h>
#undef PAGE_SIZE
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FIXED 0x10
#define MAP_ANONYMOUS 0x20
#define MAP_ANON MAP_ANONYMOUS
#define MAP_NORESERVE 0x4000
#define MAP_FAILED ((void*)-1)

static inline DWORD win_prot(int p) {
    if (p & PROT_EXEC) return (p & PROT_WRITE) ? PAGE_EXECUTE_READWRITE : (p & PROT_READ) ? PAGE_EXECUTE_READ : PAGE_EXECUTE;
    if (p & PROT_WRITE) return PAGE_READWRITE;
    if (p & PROT_READ) return PAGE_READONLY;
    return PAGE_NOACCESS;
}

static inline size_t win_alloc_size(void* base) {
    size_t t = 0;
    char* p = (char*)base;
    MEMORY_BASIC_INFORMATION m;
    while (VirtualQuery(p, &m, sizeof m) && m.AllocationBase == base) {
        t += m.RegionSize;
        p += m.RegionSize;
    }
    return t;
}

static inline void* mmap(void* addr, size_t len, int prot, int flags, int fd, off_t off) {
    DWORD wp = win_prot(prot);
    int file = !(flags & MAP_ANONYMOUS);
    DWORD p0 = file ? PAGE_READWRITE : wp;
    void* r;
    if (flags & MAP_FIXED) {
        r = VirtualAlloc(addr, len, MEM_COMMIT, p0);
        if (!r) r = VirtualAlloc(addr, len, MEM_RESERVE | MEM_COMMIT, p0);
    } else if (!file && prot == PROT_NONE) {
        r = VirtualAlloc(addr, len, MEM_RESERVE, PAGE_NOACCESS);
    } else {
        r = VirtualAlloc(addr, len, MEM_RESERVE | MEM_COMMIT, p0);
    }
    if (!r) return MAP_FAILED;
    if (file) {
        HANDLE h = (HANDLE)_get_osfhandle(fd);
        size_t done = 0;
        while (done < len) {
            OVERLAPPED o;
            ZeroMemory(&o, sizeof o);
            uint64_t pos = (uint64_t)off + done;
            o.Offset = (DWORD)pos;
            o.OffsetHigh = (DWORD)(pos >> 32);
            DWORD n = 0, c = (len - done) > 0x40000000 ? 0x40000000 : (DWORD)(len - done);
            if (!ReadFile(h, (char*)r + done, c, &n, &o) || n == 0) break;
            done += n;
        }
        if (wp != PAGE_READWRITE) {
            DWORD old;
            VirtualProtect(r, len, wp, &old);
        }
    }
    return r;
}

static inline int munmap(void* a, size_t l) {
    if (!l) return 0;
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(a, &m, sizeof m)) return -1;
    if (m.AllocationBase == a && l >= win_alloc_size(a) && VirtualFree(a, 0, MEM_RELEASE)) return 0;
    return VirtualFree(a, l, MEM_DECOMMIT) ? 0 : -1;
}

static inline int mprotect(void* a, size_t l, int prot) {
    DWORD old, wp = win_prot(prot);
    char* p = (char*)a;
    char* end = p + l;
    while (p < end) {
        MEMORY_BASIC_INFORMATION m;
        if (!VirtualQuery(p, &m, sizeof m)) { errno = ENOMEM; return -1; }
        size_t n = (char*)m.BaseAddress + m.RegionSize - p;
        if (n > (size_t)(end - p)) n = end - p;
        if (m.State == MEM_COMMIT ? !VirtualProtect(p, n, wp, &old) : !VirtualAlloc(p, n, MEM_COMMIT, wp)) { errno = ENOMEM; return -1; }
        p += n;
    }
    return 0;
}
#endif
static inline int madvise(void* a, size_t l, int adv) { return 0; }
static inline int msync(void* a, size_t l, int f) { return 0; }
static inline int mlock(const void* a, size_t l) { return 0; }
static inline int munlock(const void* a, size_t l) { return 0; }
