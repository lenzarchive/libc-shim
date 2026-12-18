#pragma once

#include <cstdint>
#include <cstring>
#include <string>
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

inline bool is_digit(char c) { return c >= '0' && c <= '9'; }

inline bool convert_printf(const char *fmt, sysv_va *ap, std::string &out, std::vector<uint64_t> &slots) {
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
        bool integer = std::strchr("diouxX", c) != nullptr;
        bool floating = std::strchr("fFeEgGaA", c) != nullptr;
        if (len == "L" && floating)
            return false;
        if (len == "q")
            len = "ll";
        if (len == "l" && (integer || c == 'n'))
            len = "ll";
        out += len;
        out += c;
        p++;
        if (floating)
            slots.push_back(va_fp(ap));
        else if (integer || std::strchr("cCsSpn", c))
            slots.push_back(va_gp(ap));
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

}
}
