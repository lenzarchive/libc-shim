#include "wchar32.h"
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#ifdef _WIN32
#include "time_win.h"
#endif

namespace shim {
namespace w32 {

size_t wcslen(const wc *s) {
    const wc *p = s;
    while (*p)
        p++;
    return (size_t) (p - s);
}

wc *wcscpy(wc *d, const wc *s) {
    wc *r = d;
    while ((*d++ = *s++))
        ;
    return r;
}

wc *wcscat(wc *d, const wc *s) {
    wcscpy(d + wcslen(d), s);
    return d;
}

wc *wcsncpy(wc *d, const wc *s, size_t n) {
    size_t i = 0;
    for (; i < n && s[i]; i++)
        d[i] = s[i];
    for (; i < n; i++)
        d[i] = 0;
    return d;
}

int wcscmp(const wc *a, const wc *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a < *b ? -1 : *a > *b ? 1 : 0;
}

int wcscoll(const wc *a, const wc *b) { return wcscmp(a, b); }
int wcscoll_l(const wc *a, const wc *b, void *) { return wcscmp(a, b); }

size_t wcsxfrm(wc *d, const wc *s, size_t n) {
    size_t l = wcslen(s);
    if (n) {
        size_t c = l < n - 1 ? l : n - 1;
        for (size_t i = 0; i < c; i++)
            d[i] = s[i];
        d[c] = 0;
    }
    return l;
}

size_t wcsxfrm_l(wc *d, const wc *s, size_t n, void *) { return wcsxfrm(d, s, n); }

wc *wmemchr(const wc *s, wc c, size_t n) {
    for (size_t i = 0; i < n; i++)
        if (s[i] == c)
            return (wc *) s + i;
    return nullptr;
}

int wmemcmp(const wc *a, const wc *b, size_t n) {
    for (size_t i = 0; i < n; i++)
        if (a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    return 0;
}

wc *wmemcpy(wc *d, const wc *s, size_t n) {
    std::memcpy(d, s, n * sizeof(wc));
    return d;
}

wc *wmemmove(wc *d, const wc *s, size_t n) {
    std::memmove(d, s, n * sizeof(wc));
    return d;
}

wc *wmemset(wc *d, wc c, size_t n) {
    for (size_t i = 0; i < n; i++)
        d[i] = c;
    return d;
}

int utf8_decode(const unsigned char *s, size_t n, wc *out) {
    if (n == 0)
        return -2;
    unsigned c = s[0];
    if (c < 0x80) {
        *out = c;
        return 1;
    }
    int k = (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    if (!k)
        return -1;
    wc v = c & (0xFFu >> (k + 1));
    for (int i = 1; i < k; i++) {
        if ((size_t) i >= n)
            return -2;
        if ((s[i] & 0xC0) != 0x80)
            return -1;
        v = (v << 6) | (s[i] & 0x3F);
    }
    static const wc mn[5] = {0, 0, 0x80, 0x800, 0x10000};
    if (v < mn[k] || v > 0x10FFFF || (v >= 0xD800 && v < 0xE000))
        return -1;
    *out = v;
    return k;
}

int utf8_encode(wc c, char *o) {
    if (c < 0x80) {
        o[0] = (char) c;
        return 1;
    }
    if (c < 0x800) {
        o[0] = (char) (0xC0 | (c >> 6));
        o[1] = (char) (0x80 | (c & 0x3F));
        return 2;
    }
    if (c < 0x10000) {
        if (c >= 0xD800 && c < 0xE000)
            return 0;
        o[0] = (char) (0xE0 | (c >> 12));
        o[1] = (char) (0x80 | ((c >> 6) & 0x3F));
        o[2] = (char) (0x80 | (c & 0x3F));
        return 3;
    }
    if (c < 0x110000) {
        o[0] = (char) (0xF0 | (c >> 18));
        o[1] = (char) (0x80 | ((c >> 12) & 0x3F));
        o[2] = (char) (0x80 | ((c >> 6) & 0x3F));
        o[3] = (char) (0x80 | (c & 0x3F));
        return 4;
    }
    return 0;
}

wi btowc(int c) { return c >= 0 && c < 0x80 ? (wi) c : 0xFFFFFFFFu; }
int wctob(wi c) { return c < 0x80 ? (int) c : -1; }

size_t mbrtowc(wc *pwc, const char *s, size_t n, void *) {
    if (!s)
        return 0;
    wc v = 0;
    int r = utf8_decode((const unsigned char *) s, n, &v);
    if (r == -1) {
        errno = EILSEQ;
        return (size_t) -1;
    }
    if (r == -2)
        return (size_t) -2;
    if (pwc)
        *pwc = v;
    return v == 0 ? 0 : (size_t) r;
}

size_t mbrlen(const char *s, size_t n, void *ps) { return mbrtowc(nullptr, s, n, ps); }

size_t wcrtomb(char *s, wc c, void *) {
    if (!s)
        return 1;
    char b[4];
    int k = utf8_encode(c, b);
    if (!k) {
        errno = EILSEQ;
        return (size_t) -1;
    }
    std::memcpy(s, b, (size_t) k);
    return (size_t) k;
}

static size_t mbs_conv(wc *dst, const char **src, size_t nms, size_t len) {
    const unsigned char *s = (const unsigned char *) *src;
    size_t cnt = 0;
    for (;;) {
        if (dst && cnt >= len) {
            *src = (const char *) s;
            return cnt;
        }
        if (nms == 0) {
            if (dst)
                *src = (const char *) s;
            return cnt;
        }
        if (*s == 0) {
            if (dst) {
                dst[cnt] = 0;
                *src = nullptr;
            }
            return cnt;
        }
        size_t av = 0;
        while (av < 4 && av < nms && s[av])
            av++;
        wc c = 0;
        int r = utf8_decode(s, av, &c);
        if (r == -2) {
            if (av < nms && s[av] == 0) {
                errno = EILSEQ;
                if (dst)
                    *src = (const char *) s;
                return (size_t) -1;
            }
            if (dst)
                *src = (const char *) s;
            return cnt;
        }
        if (r < 0) {
            errno = EILSEQ;
            if (dst)
                *src = (const char *) s;
            return (size_t) -1;
        }
        if (dst)
            dst[cnt] = c;
        cnt++;
        s += r;
        if (nms != SIZE_MAX)
            nms -= (size_t) r;
    }
}

size_t mbsrtowcs(wc *dst, const char **src, size_t len, void *) { return mbs_conv(dst, src, SIZE_MAX, len); }
size_t mbsnrtowcs(wc *dst, const char **src, size_t nms, size_t len, void *) { return mbs_conv(dst, src, nms, len); }

size_t wcsnrtombs(char *dst, const wc **src, size_t nwc, size_t len, void *) {
    const wc *s = *src;
    size_t cnt = 0;
    char b[4];
    for (;;) {
        if (nwc == 0) {
            if (dst)
                *src = s;
            return cnt;
        }
        wc c = *s;
        if (c == 0) {
            if (dst) {
                if (cnt >= len) {
                    *src = s;
                    return cnt;
                }
                dst[cnt] = 0;
                *src = nullptr;
            }
            return cnt;
        }
        int k = utf8_encode(c, b);
        if (!k) {
            errno = EILSEQ;
            if (dst)
                *src = s;
            return (size_t) -1;
        }
        if (dst) {
            if (cnt + (size_t) k > len) {
                *src = s;
                return cnt;
            }
            std::memcpy(dst + cnt, b, (size_t) k);
        }
        cnt += (size_t) k;
        s++;
        if (nwc != SIZE_MAX)
            nwc--;
    }
}

size_t wcsrtombs(char *dst, const wc **src, size_t len, void *ps) { return wcsnrtombs(dst, src, SIZE_MAX, len, ps); }

int mblen(const char *s, size_t n) {
    if (!s)
        return 0;
    size_t r = mbrtowc(nullptr, s, n, nullptr);
    return r == (size_t) -1 || r == (size_t) -2 ? -1 : (int) r;
}

int mbtowc(wc *pwc, const char *s, size_t n) {
    if (!s)
        return 0;
    size_t r = mbrtowc(pwc, s, n, nullptr);
    return r == (size_t) -1 || r == (size_t) -2 ? -1 : (int) r;
}

int wctomb(char *s, wc c) {
    if (!s)
        return 0;
    size_t r = wcrtomb(s, c, nullptr);
    return r == (size_t) -1 ? -1 : (int) r;
}

size_t mbstowcs(wc *dst, const char *src, size_t len) {
    const char *s = src;
    return mbs_conv(dst, &s, SIZE_MAX, len);
}

size_t wcstombs(char *dst, const wc *src, size_t len) {
    const wc *s = src;
    return wcsnrtombs(dst, &s, SIZE_MAX, len, nullptr);
}

static std::string narrow(const wc *s) {
    std::string n;
    for (; *s && *s < 0x80; s++)
        n += (char) *s;
    return n;
}

#define W32_NUM(ret, name, call) \
    ret name(const wc *s, wc **e) { \
        std::string n = narrow(s); \
        char *ne = nullptr; \
        ret v = call; \
        if (e) \
            *e = (wc *) s + (ne - n.c_str()); \
        return v; \
    }

long long wcstoll(const wc *s, wc **e, int base) {
    std::string n = narrow(s);
    char *ne = nullptr;
    long long v = ::strtoll(n.c_str(), &ne, base);
    if (e)
        *e = (wc *) s + (ne - n.c_str());
    return v;
}

unsigned long long wcstoull(const wc *s, wc **e, int base) {
    std::string n = narrow(s);
    char *ne = nullptr;
    unsigned long long v = ::strtoull(n.c_str(), &ne, base);
    if (e)
        *e = (wc *) s + (ne - n.c_str());
    return v;
}

W32_NUM(float, wcstof, ::strtof(n.c_str(), &ne))
W32_NUM(double, wcstod, ::strtod(n.c_str(), &ne))
W32_NUM(long double, wcstold, ::strtold(n.c_str(), &ne))

wi towlower(wi c) { return c > 0xFFFF ? c : (wi) ::towlower((wint_t) c); }
wi towupper(wi c) { return c > 0xFFFF ? c : (wi) ::towupper((wint_t) c); }
wi towlower_l(wi c, void *) { return towlower(c); }
wi towupper_l(wi c, void *) { return towupper(c); }
uint64_t wctype(const char *n) { return (uint64_t) ::wctype(n); }
int iswctype(wi c, uint64_t t) { return c > 0xFFFF ? 0 : ::iswctype((wint_t) c, (wctype_t) t); }

#define W32_ISW(n) \
    int n(wi c) { return c > 0xFFFF ? 0 : ::n((wint_t) c) != 0; } \
    int n##_l(wi c, void *) { return n(c); }
W32_ISW(iswspace)
W32_ISW(iswlower)
W32_ISW(iswupper)
W32_ISW(iswalpha)
W32_ISW(iswdigit)
W32_ISW(iswpunct)
W32_ISW(iswxdigit)
W32_ISW(iswprint)
W32_ISW(iswblank)
W32_ISW(iswcntrl)

#ifdef _WIN32
size_t wcsftime(wc *d, size_t n, const wc *fmt, const void *tm) {
    if (n == 0)
        return 0;
    std::string nf;
    for (const wc *p = fmt; *p; p++) {
        char b[4];
        int k = utf8_encode(*p, b);
        if (!k)
            return 0;
        nf.append(b, (size_t) k);
    }
    std::string out(n * 4 + 1, '\0');
    size_t r = wintm::strftime(&out[0], out.size(), nf.c_str(), (const wintm::btm *) tm);
    if (r == 0 && !nf.empty())
        return 0;
    const char *src = out.c_str();
    std::u32string w;
    size_t av = r;
    const unsigned char *u = (const unsigned char *) src;
    while (av) {
        wc c = 0;
        int k = utf8_decode(u, av < 4 ? av : 4, &c);
        if (k < 0) {
            c = 0xFFFD;
            k = 1;
        }
        w += c;
        u += k;
        av -= (size_t) k;
    }
    if (w.size() >= n)
        return 0;
    for (size_t i = 0; i < w.size(); i++)
        d[i] = w[i];
    d[w.size()] = 0;
    return w.size();
}
#endif

}
}
