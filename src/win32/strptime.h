#pragma once
#include <ctype.h>
#include <string.h>
#include <time.h>

static inline int shim_sp_num(const char** s, int lo, int hi, int maxd, int* out) {
    while (isspace((unsigned char)**s)) (*s)++;
    if (!isdigit((unsigned char)**s)) return 0;
    int v = 0, d = 0;
    while (d < maxd && isdigit((unsigned char)**s)) { v = v * 10 + (**s - '0'); (*s)++; d++; }
    if (v < lo || v > hi) return 0;
    *out = v;
    return 1;
}

static inline int shim_sp_name(const char** s, const char* const* full, const char* const* abbr, int n, int* out) {
    for (int i = 0; i < n; i++) {
        size_t l = strlen(full[i]);
        if (_strnicmp(*s, full[i], l) == 0) { *s += l; *out = i; return 1; }
    }
    for (int i = 0; i < n; i++) {
        size_t l = strlen(abbr[i]);
        if (_strnicmp(*s, abbr[i], l) == 0) { *s += l; *out = i; return 1; }
    }
    return 0;
}

static inline char* strptime(const char* s, const char* f, struct tm* tm) {
    static const char* const mf[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    static const char* const ma[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    static const char* const df[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char* const da[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    int v, pm = -1, hour12 = 0, have_ymd = 0;
    while (*f) {
        if (isspace((unsigned char)*f)) {
            while (isspace((unsigned char)*s)) s++;
            f++;
            continue;
        }
        if (*f != '%') {
            if (*s != *f) return NULL;
            s++; f++;
            continue;
        }
        f++;
        if (*f == 'E' || *f == 'O') f++;
        switch (*f++) {
            case '%': if (*s != '%') return NULL; s++; break;
            case 'n': case 't': while (isspace((unsigned char)*s)) s++; break;
            case 'Y': if (!shim_sp_num(&s, 0, 9999, 4, &v)) return NULL; tm->tm_year = v - 1900; have_ymd = 1; break;
            case 'y': if (!shim_sp_num(&s, 0, 99, 2, &v)) return NULL; tm->tm_year = v < 69 ? v + 100 : v; have_ymd = 1; break;
            case 'C': if (!shim_sp_num(&s, 0, 99, 2, &v)) return NULL; tm->tm_year = v * 100 - 1900; break;
            case 'm': if (!shim_sp_num(&s, 1, 12, 2, &v)) return NULL; tm->tm_mon = v - 1; have_ymd = 1; break;
            case 'd': case 'e': if (!shim_sp_num(&s, 1, 31, 2, &v)) return NULL; tm->tm_mday = v; have_ymd = 1; break;
            case 'H': case 'k': if (!shim_sp_num(&s, 0, 23, 2, &v)) return NULL; tm->tm_hour = v; hour12 = 0; break;
            case 'I': case 'l': if (!shim_sp_num(&s, 1, 12, 2, &v)) return NULL; tm->tm_hour = v % 12; hour12 = 1; break;
            case 'M': if (!shim_sp_num(&s, 0, 59, 2, &v)) return NULL; tm->tm_min = v; break;
            case 'S': if (!shim_sp_num(&s, 0, 61, 2, &v)) return NULL; tm->tm_sec = v; break;
            case 'j': if (!shim_sp_num(&s, 1, 366, 3, &v)) return NULL; tm->tm_yday = v - 1; break;
            case 'u': if (!shim_sp_num(&s, 1, 7, 1, &v)) return NULL; tm->tm_wday = v % 7; break;
            case 'w': if (!shim_sp_num(&s, 0, 6, 1, &v)) return NULL; tm->tm_wday = v; break;
            case 'b': case 'B': case 'h': if (!shim_sp_name(&s, mf, ma, 12, &v)) return NULL; tm->tm_mon = v; have_ymd = 1; break;
            case 'a': case 'A': if (!shim_sp_name(&s, df, da, 7, &v)) return NULL; tm->tm_wday = v; break;
            case 'p': case 'P':
                if (_strnicmp(s, "AM", 2) == 0) pm = 0;
                else if (_strnicmp(s, "PM", 2) == 0) pm = 1;
                else return NULL;
                s += 2;
                break;
            case 'T': s = strptime(s, "%H:%M:%S", tm); if (!s) return NULL; break;
            case 'R': s = strptime(s, "%H:%M", tm); if (!s) return NULL; break;
            case 'D': s = strptime(s, "%m/%d/%y", tm); if (!s) return NULL; break;
            case 'F': s = strptime(s, "%Y-%m-%d", tm); if (!s) return NULL; break;
            case 'r': s = strptime(s, "%I:%M:%S %p", tm); if (!s) return NULL; break;
            case 'z': {
                while (isspace((unsigned char)*s)) s++;
                if (*s == 'Z') { s++; break; }
                if (*s != '+' && *s != '-') return NULL;
                s++;
                int h, m = 0;
                if (!shim_sp_num(&s, 0, 14, 2, &h)) return NULL;
                if (*s == ':') s++;
                if (isdigit((unsigned char)*s) && !shim_sp_num(&s, 0, 59, 2, &m)) return NULL;
                break;
            }
            case 'Z': while (isalpha((unsigned char)*s)) s++; break;
            default: return NULL;
        }
    }
    if (hour12 && pm == 1) tm->tm_hour += 12;
    else if (!hour12 && pm == 1 && tm->tm_hour < 12) tm->tm_hour += 12;
    if (have_ymd) {
        static const int cum[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
        int y = tm->tm_year + 1900, m = tm->tm_mon, d = tm->tm_mday;
        int leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
        tm->tm_yday = cum[m] + d - 1 + (leap && m > 1 ? 1 : 0);
        int yy = y - (m < 2);
        static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
        tm->tm_wday = (yy + yy / 4 - yy / 100 + yy / 400 + t[m] + d) % 7;
    }
    return (char*)s;
}
static inline char* strptime_l(const char* s, const char* f, struct tm* t, void* l) { return strptime(s, f, t); }
