#include <ctime>
#include <cstring>
#include "time_win.h"

namespace shim {
namespace wintm {

static void to_host(const btm &b, struct tm &h) {
    std::memset(&h, 0, sizeof(h));
    h.tm_sec = b.tm_sec;
    h.tm_min = b.tm_min;
    h.tm_hour = b.tm_hour;
    h.tm_mday = b.tm_mday;
    h.tm_mon = b.tm_mon;
    h.tm_year = b.tm_year;
    h.tm_wday = b.tm_wday;
    h.tm_yday = b.tm_yday;
    h.tm_isdst = b.tm_isdst;
}

static void from_host(const struct tm &h, btm &b, bool local) {
    b.tm_sec = h.tm_sec;
    b.tm_min = h.tm_min;
    b.tm_hour = h.tm_hour;
    b.tm_mday = h.tm_mday;
    b.tm_mon = h.tm_mon;
    b.tm_year = h.tm_year;
    b.tm_wday = h.tm_wday;
    b.tm_yday = h.tm_yday;
    b.tm_isdst = h.tm_isdst;
    if (local) {
        _tzset();
        long tz = 0, bias = 0;
        _get_timezone(&tz);
        _get_dstbias(&bias);
        b.tm_gmtoff = -(int64_t) tz - (h.tm_isdst > 0 ? (int64_t) bias : 0);
        b.tm_zone = _tzname[h.tm_isdst > 0 ? 1 : 0];
    } else {
        b.tm_gmtoff = 0;
        b.tm_zone = "GMT";
    }
}

btm *gmtime_r(const int64_t *t, btm *r) {
    time_t tt = (time_t) *t;
    struct tm h;
    if (gmtime_s(&h, &tt) != 0)
        return nullptr;
    from_host(h, *r, false);
    return r;
}

btm *gmtime(const int64_t *t) {
    static thread_local btm buf;
    return gmtime_r(t, &buf);
}

btm *localtime_r(const int64_t *t, btm *r) {
    time_t tt = (time_t) *t;
    struct tm h;
    if (localtime_s(&h, &tt) != 0)
        return nullptr;
    from_host(h, *r, true);
    return r;
}

btm *localtime(const int64_t *t) {
    static thread_local btm buf;
    return localtime_r(t, &buf);
}

int64_t mktime(btm *t) {
    struct tm h;
    to_host(*t, h);
    time_t r = ::mktime(&h);
    if (r != (time_t) -1)
        from_host(h, *t, true);
    return (int64_t) r;
}

int64_t timegm(btm *t) {
    struct tm h;
    to_host(*t, h);
    time_t r = _mkgmtime(&h);
    if (r != (time_t) -1)
        from_host(h, *t, false);
    return (int64_t) r;
}

char *asctime_r(const btm *t, char *buf) {
    struct tm h;
    to_host(*t, h);
    return asctime_s(buf, 26, &h) == 0 ? buf : nullptr;
}

char *asctime(const btm *t) {
    static thread_local char buf[32];
    return asctime_r(t, buf);
}

size_t strftime(char *s, size_t max, const char *fmt, const btm *t) {
    struct tm h;
    to_host(*t, h);
    return ::strftime(s, max, fmt, &h);
}

size_t strftime_l(char *s, size_t max, const char *fmt, const btm *t, void *loc) {
    return wintm::strftime(s, max, fmt, t);
}

}
}
