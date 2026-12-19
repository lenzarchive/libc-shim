#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include <libc_shim_abi.h>

namespace shim {
namespace win32 {

using sysv_va = abi::sysv_va;

inline uint64_t va_gp(sysv_va *ap) {
    uint64_t v;
    if (ap->gp_offset < 48) {
        std::memcpy(&v, (char *) ap->reg_save + ap->gp_offset, 8);
        ap->gp_offset += 8;
    } else {
        std::memcpy(&v, ap->overflow, 8);
        ap->overflow = (char *) ap->overflow + 8;
    }
    return v;
}

inline uint64_t va_fp(sysv_va *ap) {
    uint64_t v;
    if (ap->fp_offset < 176) {
        std::memcpy(&v, (char *) ap->reg_save + ap->fp_offset, 8);
        ap->fp_offset += 16;
    } else {
        std::memcpy(&v, ap->overflow, 8);
        ap->overflow = (char *) ap->overflow + 8;
    }
    return v;
}

inline uint64_t va_ld(sysv_va *ap) {
    static_assert(sizeof(long double) == 16 && __LDBL_MANT_DIG__ == 64, "x87 long double expected");
    uintptr_t a = ((uintptr_t) ap->overflow + 15) & ~(uintptr_t) 15;
    long double v = 0;
    std::memcpy(&v, (const void *) a, 10);
    ap->overflow = (void *) (a + 16);
    double d = (double) v;
    uint64_t u;
    std::memcpy(&u, &d, 8);
    return u;
}

inline bool is_digit(char c) { return c >= '0' && c <= '9'; }

inline int printf_kind(std::string &len, char c) {
    bool integer = std::strchr("diouxX", c) != nullptr;
    bool floating = std::strchr("fFeEgGaA", c) != nullptr;
    if (len == "q")
        len = "ll";
    if (len == "l" && (integer || c == 'n'))
        len = "ll";
    if (floating) {
        if (len == "L") {
            len.clear();
            return 2;
        }
        return 1;
    }
    return integer || std::strchr("cCsSpn", c) ? 0 : -1;
}

inline uint64_t va_read(int kind, sysv_va *ap) {
    return kind == 1 ? va_fp(ap) : kind == 2 ? va_ld(ap) : va_gp(ap);
}

inline bool parse_argpos(const char *&p, int &n) {
    const char *q = p;
    int v = 0;
    while (is_digit(*q) && v < 4096)
        v = v * 10 + (*q++ - '0');
    if (q == p || *q != '$' || v < 1 || v > 4096)
        return false;
    n = v;
    p = q + 1;
    return true;
}

inline bool has_positional(const char *p) {
    while (*p) {
        if (*p++ != '%')
            continue;
        if (*p == '%') {
            p++;
            continue;
        }
        const char *q = p;
        while (is_digit(*q))
            q++;
        if (q > p && *q == '$')
            return true;
    }
    return false;
}

inline bool convert_printf_pos(const char *fmt, sysv_va *ap, std::string &out, std::vector<uint64_t> &slots) {
    std::vector<int> kinds;
    std::vector<std::pair<int, int>> refs;
    auto note = [&](int pos, int kind) {
        if ((int) kinds.size() < pos)
            kinds.resize(pos, -1);
        if (kinds[pos - 1] != -1 && kinds[pos - 1] != kind)
            return false;
        kinds[pos - 1] = kind;
        refs.emplace_back(pos, kind);
        return true;
    };
    auto star = [&](const char *&p) {
        out += *p++;
        int n;
        return parse_argpos(p, n) && note(n, 0);
    };
    const char *p = fmt;
    while (*p) {
        if (*p != '%') {
            out += *p++;
            continue;
        }
        p++;
        if (*p == '%') {
            out += "%%";
            p++;
            continue;
        }
        out += '%';
        int pos;
        if (!parse_argpos(p, pos))
            return false;
        while (*p && std::strchr("-+ #0'", *p))
            out += *p++;
        if (*p == '*') {
            if (!star(p))
                return false;
        } else {
            while (is_digit(*p))
                out += *p++;
        }
        if (*p == '.') {
            out += *p++;
            if (*p == '*') {
                if (!star(p))
                    return false;
            } else {
                while (is_digit(*p))
                    out += *p++;
            }
        }
        std::string len;
        while (*p && std::strchr("hlLqjzt", *p))
            len += *p++;
        char c = *p;
        if (!c)
            return false;
        int k = printf_kind(len, c);
        if (k < 0)
            return false;
        out += len;
        out += c;
        p++;
        if (!note(pos, k))
            return false;
    }
    std::vector<uint64_t> vals(kinds.size());
    for (size_t i = 0; i < kinds.size(); i++) {
        if (kinds[i] < 0)
            return false;
        vals[i] = va_read(kinds[i], ap);
    }
    for (auto &r : refs)
        slots.push_back(vals[r.first - 1]);
    return true;
}

inline bool convert_printf(const char *fmt, sysv_va *ap, std::string &out, std::vector<uint64_t> &slots) {
    if (has_positional(fmt))
        return convert_printf_pos(fmt, ap, out, slots);
    const char *p = fmt;
    while (*p) {
        if (*p != '%') {
            out += *p++;
            continue;
        }
        out += *p++;
        if (*p == '%') {
            out += *p++;
            continue;
        }
        while (*p && std::strchr("-+ #0'", *p))
            out += *p++;
        if (*p == '*') {
            slots.push_back(va_gp(ap));
            out += *p++;
        } else {
            while (is_digit(*p))
                out += *p++;
        }
        if (*p == '.') {
            out += *p++;
            if (*p == '*') {
                slots.push_back(va_gp(ap));
                out += *p++;
            } else {
                while (is_digit(*p))
                    out += *p++;
            }
        }
        std::string len;
        while (*p && std::strchr("hlLqjzt", *p))
            len += *p++;
        char c = *p;
        if (!c)
            return false;
        int k = printf_kind(len, c);
        out += len;
        out += c;
        p++;
        if (k >= 0)
            slots.push_back(va_read(k, ap));
    }
    return true;
}

inline bool convert_scanf(const char *fmt, sysv_va *ap, std::string &out, std::vector<uint64_t> &slots) {
    const char *p = fmt;
    while (*p) {
        if (*p != '%') {
            out += *p++;
            continue;
        }
        out += *p++;
        if (*p == '%') {
            out += *p++;
            continue;
        }
        bool suppress = false;
        if (*p == '*') {
            suppress = true;
            out += *p++;
        }
        while (is_digit(*p))
            out += *p++;
        std::string len;
        while (*p && std::strchr("hlLqjzt", *p))
            len += *p++;
        char c = *p;
        if (!c)
            return false;
        bool integer = std::strchr("diouxXn", c) != nullptr;
        if (len == "L" && std::strchr("fFeEgGaA", c))
            return false;
        if (len == "q")
            len = "ll";
        if (len == "l" && integer)
            len = "ll";
        out += len;
        out += c;
        p++;
        if (c == '[') {
            if (*p == '^')
                out += *p++;
            if (*p == ']')
                out += *p++;
            while (*p && *p != ']')
                out += *p++;
            if (*p)
                out += *p++;
        }
        if (!suppress && c != '%')
            slots.push_back(va_gp(ap));
    }
    return true;
}


inline bool utf32_to_utf8(const char32_t *in, std::string &out) {
    for (; *in; in++) {
        char32_t c = *in;
        if (c < 0x80) {
            out += (char) c;
        } else if (c < 0x800) {
            out += (char) (0xC0 | (c >> 6));
            out += (char) (0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            if (c >= 0xD800 && c < 0xE000)
                return false;
            out += (char) (0xE0 | (c >> 12));
            out += (char) (0x80 | ((c >> 6) & 0x3F));
            out += (char) (0x80 | (c & 0x3F));
        } else if (c < 0x110000) {
            out += (char) (0xF0 | (c >> 18));
            out += (char) (0x80 | ((c >> 12) & 0x3F));
            out += (char) (0x80 | ((c >> 6) & 0x3F));
            out += (char) (0x80 | (c & 0x3F));
        } else {
            return false;
        }
    }
    return true;
}

inline std::u32string utf8_to_utf32(const std::string &in) {
    std::u32string out;
    size_t i = 0;
    while (i < in.size()) {
        unsigned char c = (unsigned char) in[i];
        int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        if (n < 0 || i + n >= in.size()) {
            out += (char32_t) 0xFFFD;
            i++;
            continue;
        }
        char32_t v = n == 0 ? c : n == 1 ? (c & 0x1F) : n == 2 ? (c & 0x0F) : (c & 0x07);
        bool ok = true;
        for (int k = 1; k <= n; k++) {
            unsigned char d = (unsigned char) in[i + k];
            if ((d & 0xC0) != 0x80) {
                ok = false;
                break;
            }
            v = (v << 6) | (d & 0x3F);
        }
        if (!ok) {
            out += (char32_t) 0xFFFD;
            i++;
            continue;
        }
        out += v;
        i += n + 1;
    }
    return out;
}

inline bool wide_fmt_supported(const std::string &fmt) {
    const char *p = fmt.c_str();
    while (*p) {
        if (*p++ != '%')
            continue;
        if (*p == '%') {
            p++;
            continue;
        }
        while (*p && std::strchr("0123456789$-+ #'.*hjzt", *p))
            p++;
        bool l = false;
        while (*p == 'l' || *p == 'L' || *p == 'q') {
            l |= *p == 'l';
            p++;
        }
        if (*p == 'S' || *p == 'C' || (l && (*p == 's' || *p == 'c')))
            return false;
        if (*p)
            p++;
    }
    return true;
}
}
}
