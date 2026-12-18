#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "va.h"

namespace shim {
namespace winva {

struct printf_args {
    std::string fmt;
    std::vector<uint64_t> slots;
    bool ok;

    printf_args(const char *f, sysv_va *ap) {
        ok = win32::convert_printf(f, ap, fmt, slots);
        slots.push_back(0);
    }
    va_list ms() {
        return reinterpret_cast<va_list>(slots.data());
    }
};

struct scanf_args {
    std::string fmt;
    std::vector<uint64_t> slots;
    bool ok;

    scanf_args(const char *f, sysv_va *ap) {
        ok = win32::convert_scanf(f, ap, fmt, slots);
        slots.push_back(0);
    }
    va_list ms() {
        return reinterpret_cast<va_list>(slots.data());
    }
};

int vsnprintf(char *buf, size_t n, const char *fmt, sysv_va *ap) {
    printf_args a(fmt, ap);
    if (!a.ok) { errno = EINVAL; return -1; }
    return ::vsnprintf(buf, n, a.fmt.c_str(), a.ms());
}

int vsprintf(char *buf, const char *fmt, sysv_va *ap) {
    printf_args a(fmt, ap);
    if (!a.ok) { errno = EINVAL; return -1; }
    return ::vsprintf(buf, a.fmt.c_str(), a.ms());
}

int vprintf(const char *fmt, sysv_va *ap) {
    printf_args a(fmt, ap);
    if (!a.ok) { errno = EINVAL; return -1; }
    return ::vprintf(a.fmt.c_str(), a.ms());
}

int vfprintf(::FILE *fp, const char *fmt, sysv_va *ap) {
    printf_args a(fmt, ap);
    if (!a.ok) { errno = EINVAL; return -1; }
    return ::vfprintf(fp, a.fmt.c_str(), a.ms());
}

int vasprintf(char **out, const char *fmt, sysv_va *ap) {
    printf_args a(fmt, ap);
    if (!a.ok) { errno = EINVAL; return -1; }
    int n = ::vsnprintf(nullptr, 0, a.fmt.c_str(), a.ms());
    if (n < 0)
        return -1;
    char *buf = (char *) malloc((size_t) n + 1);
    if (!buf) { errno = ENOMEM; return -1; }
    int r = ::vsnprintf(buf, (size_t) n + 1, a.fmt.c_str(), a.ms());
    *out = buf;
    return r;
}

int vsscanf(const char *str, const char *fmt, sysv_va *ap) {
    scanf_args a(fmt, ap);
    if (!a.ok) { errno = EINVAL; return -1; }
    return ::vsscanf(str, a.fmt.c_str(), a.ms());
}

int vscanf(const char *fmt, sysv_va *ap) {
    scanf_args a(fmt, ap);
    if (!a.ok) { errno = EINVAL; return -1; }
    return ::vscanf(a.fmt.c_str(), a.ms());
}

int vfscanf(::FILE *fp, const char *fmt, sysv_va *ap) {
    scanf_args a(fmt, ap);
    if (!a.ok) { errno = EINVAL; return -1; }
    return ::vfscanf(fp, a.fmt.c_str(), a.ms());
}

int __vsprintf_chk(char *dst, int, size_t, const char *fmt, sysv_va *ap) {
    return winva::vsprintf(dst, fmt, ap);
}

int __vsnprintf_chk(char *dst, size_t in_len, int, size_t max_len, const char *fmt, sysv_va *ap) {
    if (in_len > max_len) {
        fprintf(stderr, "detected write past buffer");
        abort();
    }
    return winva::vsnprintf(dst, in_len, fmt, ap);
}

}
}
