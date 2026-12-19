#pragma once
#include <ctype.h>
#include <string.h>
#define FNM_NOMATCH 1
#define FNM_NOESCAPE 0x01
#define FNM_PATHNAME 0x02
#define FNM_PERIOD 0x04
#define FNM_LEADING_DIR 0x08
#define FNM_CASEFOLD 0x10

static inline int shim_fnm_fold(int c, int f) { return (f & FNM_CASEFOLD) ? tolower((unsigned char)c) : c; }

static inline const char* shim_fnm_class(const char* p, int c, int f, int* ok) {
    int neg = 0, hit = 0, first = 1;
    if (*p == '!' || *p == '^') { neg = 1; p++; }
    for (;; first = 0) {
        if (*p == 0) { *ok = -1; return p; }
        if (*p == ']' && !first) { p++; break; }
        int lo = (unsigned char)*p++;
        if (lo == '\\' && !(f & FNM_NOESCAPE) && *p) lo = (unsigned char)*p++;
        int hi = lo;
        if (*p == '-' && p[1] && p[1] != ']') {
            p++;
            hi = (unsigned char)*p++;
            if (hi == '\\' && !(f & FNM_NOESCAPE) && *p) hi = (unsigned char)*p++;
        }
        lo = shim_fnm_fold(lo, f);
        hi = shim_fnm_fold(hi, f);
        if (c >= lo && c <= hi) hit = 1;
    }
    *ok = (hit != neg);
    return p;
}

static inline int shim_fnm_match(const char* p, const char* s, const char* start, int f) {
    for (;;) {
        char pc = *p;
        if (pc == 0) {
            if (*s == 0) return 0;
            if ((f & FNM_LEADING_DIR) && *s == '/') return 0;
            return FNM_NOMATCH;
        }
        if (pc == '*') {
            while (*p == '*') p++;
            if (*s == '.' && (f & FNM_PERIOD) && (s == start || ((f & FNM_PATHNAME) && s[-1] == '/')))
                return FNM_NOMATCH;
            if (*p == 0) {
                if (f & FNM_PATHNAME) return strchr(s, '/') ? ((f & FNM_LEADING_DIR) ? 0 : FNM_NOMATCH) : 0;
                return 0;
            }
            for (const char* t = s;; t++) {
                if (shim_fnm_match(p, t, start, f) == 0) return 0;
                if (*t == 0 || ((f & FNM_PATHNAME) && *t == '/')) return FNM_NOMATCH;
            }
        }
        if (*s == 0) return FNM_NOMATCH;
        int sc = (unsigned char)*s;
        if (pc == '?') {
            if ((f & FNM_PATHNAME) && sc == '/') return FNM_NOMATCH;
            if (sc == '.' && (f & FNM_PERIOD) && (s == start || ((f & FNM_PATHNAME) && s[-1] == '/')))
                return FNM_NOMATCH;
            p++; s++;
            continue;
        }
        if (pc == '[') {
            if ((f & FNM_PATHNAME) && sc == '/') return FNM_NOMATCH;
            if (sc == '.' && (f & FNM_PERIOD) && (s == start || ((f & FNM_PATHNAME) && s[-1] == '/')))
                return FNM_NOMATCH;
            int ok = 0;
            const char* q = shim_fnm_class(p + 1, shim_fnm_fold(sc, f), f, &ok);
            if (ok < 0) {
                if (sc != '[') return FNM_NOMATCH;
                p++; s++;
                continue;
            }
            if (!ok) return FNM_NOMATCH;
            p = q; s++;
            continue;
        }
        if (pc == '\\' && !(f & FNM_NOESCAPE) && p[1]) { p++; pc = *p; }
        if (shim_fnm_fold((unsigned char)pc, f) != shim_fnm_fold(sc, f)) return FNM_NOMATCH;
        p++; s++;
    }
}

static inline int fnmatch(const char* p, const char* s, int f) { return shim_fnm_match(p, s, s, f); }
