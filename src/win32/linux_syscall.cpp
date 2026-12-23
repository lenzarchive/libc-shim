#include <algorithm>
#include <libc_shim.h>
#include "../common.h"
#include "../errno.h"
#include "../file_misc.h"
#include "../stat.h"
#include "../statvfs.h"
#include "../iorewrite.h"
#include "fdops.h"
#include <windows.h>
#include <io.h>
#include <unistd.h>
#include <sys/mman.h>
#include <string>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <log.h>

namespace {

int64_t raw_error() {
    int host = errno;
    if (host != 0)
        return -(int64_t) shim::bionic::translate_errno_from_host(host);
    shim::bionic::update_errno();
    int e = *shim::bionic::get_errno();
    if (e <= 0)
        e = EIO;
    return -(int64_t) e;
}

int64_t traced_raw_syscall(int64_t nr, uint64_t a1, uint64_t a2, uint64_t a3,
                           uint64_t a4, uint64_t a5, uint64_t a6) {
    int64_t r = shim::mcpelauncher_raw_syscall(nr, a1, a2, a3, a4, a5, a6);
    if (getenv("MCPELAUNCHER_TRACE_COMPAT"))
        Log::info("Trace/Syscall", "nr=%lld a1=0x%llx a2=0x%llx result=%lld", (long long) nr,
                  (unsigned long long) a1, (unsigned long long) a2, (long long) r);
    return r;
}

void *raw_syscall_stub() {
    static void *stub = nullptr;
    if (!stub)
        stub = shim::abi::wrap_fwd(traced_raw_syscall);
    return stub;
}

bool path_is_pairip(const char *path) {
    if (!path)
        return false;
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    const char *bs = strrchr(base, '\\');
    base = bs ? bs + 1 : base;
    return strcmp(base, "libpairipcore.so") == 0;
}

unsigned char *find_code(uintptr_t image, const unsigned char *pattern, size_t length) {
    auto *header = (const unsigned char *) image;
    if (memcmp(header, "\177ELF", 4) != 0)
        return nullptr;
    uint64_t phoff;
    uint16_t phentsize, phnum;
    memcpy(&phoff, header + 32, 8);
    memcpy(&phentsize, header + 54, 2);
    memcpy(&phnum, header + 56, 2);
    for (size_t i = 0; i < phnum; i++) {
        const unsigned char *ph = header + phoff + i * phentsize;
        uint32_t type, flags;
        uint64_t vaddr, filesz;
        memcpy(&type, ph, 4);
        memcpy(&flags, ph + 4, 4);
        memcpy(&vaddr, ph + 16, 8);
        memcpy(&filesz, ph + 32, 8);
        if (type != 1 || !(flags & 1))
            continue;
        auto *begin = (unsigned char *) (image + vaddr);
        auto *end = begin + filesz;
        auto *found = std::search(begin, end, pattern, pattern + length);
        if (found != end)
            return found;
    }
    return nullptr;
}

int patch_raw_wrapper(uintptr_t image) {
    static const unsigned char original[25] = {
        0x89, 0xf8, 0x48, 0x89, 0xf7, 0x48, 0x89, 0xd6, 0x48, 0x89, 0xca,
        0x4d, 0x89, 0xc2, 0x4d, 0x89, 0xc8, 0x4c, 0x8b, 0x4c, 0x24, 0x08,
        0x0f, 0x05, 0xc3
    };
    void *target = raw_syscall_stub();
    if (!target) {
        Log::warn("Shim/Syscall", "failed to create raw syscall stub");
        return 1;
    }
    unsigned char jump[12];
    jump[0] = 0x48;
    jump[1] = 0xb8;
    uint64_t t = (uint64_t) (uintptr_t) target;
    memcpy(jump + 2, &t, 8);
    jump[10] = 0xff;
    jump[11] = 0xe0;

    if (unsigned char *code = find_code(image, original, sizeof(original))) {
        DWORD old_protect = 0;
        if (!VirtualProtect(code, sizeof(jump), PAGE_EXECUTE_READWRITE, &old_protect)) {
            Log::warn("Shim/Syscall", "VirtualProtect failed for raw syscall wrapper: %lu", GetLastError());
            return 1;
        }
        memcpy(code, jump, sizeof(jump));
        FlushInstructionCache(GetCurrentProcess(), code, sizeof(jump));
        DWORD ignored = 0;
        VirtualProtect(code, sizeof(jump), old_protect, &ignored);
        Log::info("Shim/Syscall", "patched libpairipcore raw syscall wrapper at %p -> %p", (void *) code, target);
        return 0;
    }
    if (find_code(image, jump, sizeof(jump))) {
        Log::info("Shim/Syscall", "libpairipcore raw syscall wrapper already patched");
        return 0;
    }
    Log::warn("Shim/Syscall", "libpairipcore raw syscall wrapper not found");
    return 1;
}

}

int64_t shim::mcpelauncher_raw_syscall(int64_t sysno, uint64_t a1, uint64_t a2,
                                        uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
    (void) a6;
    errno = 0;
    WSASetLastError(0);
    switch (sysno) {
        case 0: {
            ssize_t r = winfd::read((int) a1, (void *) (uintptr_t) a2, (size_t) a3);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 1: {
            ssize_t r = winfd::write((int) a1, (const void *) (uintptr_t) a2, (size_t) a3);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 2: {
            const char *path = (const char *) (uintptr_t) a1;
            if (!path)
                return -14;
            int r = shim::open(path, (bionic::file_status_flags) (uint32_t) a2, (int) a3);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 3: {
            int r = winfd::close((int) a1);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 4: {
            const char *path = (const char *) (uintptr_t) a1;
            auto *st = (bionic::stat *) (uintptr_t) a2;
            if (!path || !st)
                return -14;
            std::string p = iorewrite0(path);
            int r = shim::stat(p.c_str(), st);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 5: {
            int r = shim::fstat((int) a1, (bionic::stat *) (uintptr_t) a2);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 6: {
            const char *path = (const char *) (uintptr_t) a1;
            auto *st = (bionic::stat *) (uintptr_t) a2;
            if (!path || !st)
                return -14;
            std::string p = iorewrite0(path);
            int r = shim::lstat(p.c_str(), st);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 8: {
            int64_t r;
            if (winfd::is_dir_fd((int) a1))
                r = winfd::lseek_dir((int) a1, (int64_t) a2, (int) a3);
            else
                r = _lseeki64((int) a1, (int64_t) a2, (int) a3);
            return r < 0 ? raw_error() : r;
        }
        case 9: {
            void *r = shim::mmap((void *) (uintptr_t) a1, (size_t) a2, (int) a3,
                                 (bionic::mmap_flags) (int) a4, (int) a5, (bionic::off_t) a6);
            if (r == MAP_FAILED)
                return raw_error();
            return (int64_t) (uintptr_t) r;
        }
        case 10: {
            int r = ::mprotect((void *) (uintptr_t) a1, (size_t) a2, (int) a3);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 11: {
            int r = ::munmap((void *) (uintptr_t) a1, (size_t) a2);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 21: {
            const char *path = (const char *) (uintptr_t) a1;
            if (!path)
                return -14;
            int r = ::access(iorewrite0(path).data(), (int) a2);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 39:
            return (int64_t) ::getpid();
        case 72: {
            int r = shim::fcntl((int) a1, (bionic::fcntl_index) (int) a2, (void *) (uintptr_t) a3);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 96: {
            auto *tv = (bionic::timeval *) (uintptr_t) a1;
            if (!tv)
                return -14;
            int r = shim::gettimeofday(tv, nullptr);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 138: {
            int r = shim::fstatfs((int) a1, (fsstat *) (uintptr_t) a2);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 186:
            return (int64_t) shim::gettid();
        case 217: {
            ssize_t r = winfd::getdents64((int) a1, (void *) (uintptr_t) a2, (size_t) a3);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 228: {
            int r = shim::clock_gettime((bionic::clock_type) (uint32_t) a1, (struct timespec *) (uintptr_t) a2);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 257: {
            int r = shim::openat((int) a1, (const char *) (uintptr_t) a2, (bionic::file_status_flags) (uint32_t) a3, (int) a4);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 262: {
            int dirfd = (int) a1;
            const char *path = (const char *) (uintptr_t) a2;
            auto *st = (bionic::stat *) (uintptr_t) a4;
            int flags = (int) a5;
            if (!path || !st)
                return -14;
            bool absolute = path[0] == '/' || path[0] == '\\' || (path[0] && path[1] == ':');
            if (dirfd != -100 && !absolute && path[0] != '\0')
                return -38;
            int r;
            if ((flags & 0x1000) && path[0] == '\0')
                r = shim::fstat(dirfd, st);
            else {
                std::string p = iorewrite0(path);
                r = (flags & 0x100) ? shim::lstat(p.c_str(), st) : shim::stat(p.c_str(), st);
            }
            return r < 0 ? raw_error() : (int64_t) r;
        }
        case 269: {
            int dirfd = (int) a1;
            const char *path = (const char *) (uintptr_t) a2;
            if (!path)
                return -14;
            bool absolute = path[0] == '/' || path[0] == '\\' || (path[0] && path[1] == ':');
            if (dirfd != -100 && !absolute && path[0] != '\0')
                return -38;
            int r = ::access(iorewrite0(path).data(), (int) a3);
            return r < 0 ? raw_error() : (int64_t) r;
        }
        default:
            Log::warn("Shim/Syscall", "unsupported raw syscall %lld", (long long) sysno);
            return -38;
    }
}

// Called by pairip_reloc_repair.cpp when libpairipcore.so is loaded.
int pairip_patch_raw_wrapper(uintptr_t base, uintptr_t load_bias, size_t size) {
    uintptr_t image = load_bias ? load_bias : base;
    if (!image || (size != 0 && size < 64)) {
        Log::warn("Shim/Syscall", "libpairipcore image too small or invalid: base=%p bias=%p size=%zu",
                  (void *) base, (void *) load_bias, size);
        return 1;
    }
    return patch_raw_wrapper(image);
}
