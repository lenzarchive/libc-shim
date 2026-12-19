#pragma once

#include <cstddef>
#include <cstdio>
#include "va_convert.h"

namespace shim {
namespace winva {

using sysv_va = abi::sysv_va;

int vsnprintf(char *buf, size_t n, const char *fmt, sysv_va *ap);
int vsprintf(char *buf, const char *fmt, sysv_va *ap);
int vprintf(const char *fmt, sysv_va *ap);
int vfprintf(::FILE *fp, const char *fmt, sysv_va *ap);
int vasprintf(char **out, const char *fmt, sysv_va *ap);
int vsscanf(const char *str, const char *fmt, sysv_va *ap);
int vscanf(const char *fmt, sysv_va *ap);
int vfscanf(::FILE *fp, const char *fmt, sysv_va *ap);
int __vsprintf_chk(char *dst, int flags, size_t dst_len, const char *fmt, sysv_va *ap);
int __vsnprintf_chk(char *dst, size_t in_len, int flags, size_t max_len, const char *fmt, sysv_va *ap);
int vswprintf(char32_t *buf, size_t n, const char32_t *fmt, sysv_va *ap);

}
}
