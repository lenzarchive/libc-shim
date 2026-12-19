#pragma once

#include <cstddef>
#include <cstdint>

namespace shim {
namespace w32 {

typedef char32_t wc;
typedef uint32_t wi;

size_t wcslen(const wc *s);
wc *wcscpy(wc *d, const wc *s);
wc *wcscat(wc *d, const wc *s);
wc *wcsncpy(wc *d, const wc *s, size_t n);
int wcscmp(const wc *a, const wc *b);
int wcscoll(const wc *a, const wc *b);
int wcscoll_l(const wc *a, const wc *b, void *l);
size_t wcsxfrm(wc *d, const wc *s, size_t n);
size_t wcsxfrm_l(wc *d, const wc *s, size_t n, void *l);
wc *wmemchr(const wc *s, wc c, size_t n);
int wmemcmp(const wc *a, const wc *b, size_t n);
wc *wmemcpy(wc *d, const wc *s, size_t n);
wc *wmemmove(wc *d, const wc *s, size_t n);
wc *wmemset(wc *d, wc c, size_t n);

wi btowc(int c);
int wctob(wi c);
size_t mbrtowc(wc *pwc, const char *s, size_t n, void *ps);
size_t mbrlen(const char *s, size_t n, void *ps);
size_t wcrtomb(char *s, wc c, void *ps);
size_t mbsrtowcs(wc *dst, const char **src, size_t len, void *ps);
size_t mbsnrtowcs(wc *dst, const char **src, size_t nms, size_t len, void *ps);
size_t wcsrtombs(char *dst, const wc **src, size_t len, void *ps);
size_t wcsnrtombs(char *dst, const wc **src, size_t nwc, size_t len, void *ps);
int mblen(const char *s, size_t n);
int mbtowc(wc *pwc, const char *s, size_t n);
int wctomb(char *s, wc c);
size_t mbstowcs(wc *dst, const char *src, size_t len);
size_t wcstombs(char *dst, const wc *src, size_t len);

long long wcstoll(const wc *s, wc **e, int base);
unsigned long long wcstoull(const wc *s, wc **e, int base);
float wcstof(const wc *s, wc **e);
double wcstod(const wc *s, wc **e);
long double wcstold(const wc *s, wc **e);

wi towlower(wi c);
wi towupper(wi c);
wi towlower_l(wi c, void *l);
wi towupper_l(wi c, void *l);
uint64_t wctype(const char *n);
int iswctype(wi c, uint64_t t);

#define W32_DECL_ISW(n) int n(wi c); int n##_l(wi c, void *l);
W32_DECL_ISW(iswspace)
W32_DECL_ISW(iswlower)
W32_DECL_ISW(iswupper)
W32_DECL_ISW(iswalpha)
W32_DECL_ISW(iswdigit)
W32_DECL_ISW(iswpunct)
W32_DECL_ISW(iswxdigit)
W32_DECL_ISW(iswprint)
W32_DECL_ISW(iswblank)
W32_DECL_ISW(iswcntrl)
#undef W32_DECL_ISW

#ifdef _WIN32
size_t wcsftime(wc *d, size_t n, const wc *fmt, const void *tm);
#endif

int utf8_decode(const unsigned char *s, size_t n, wc *out);
int utf8_encode(wc c, char *out);

}
}
