#pragma once

#include <cstddef>
#include <cstdint>

namespace shim {
namespace wintm {

struct btm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
    int64_t tm_gmtoff;
    const char *tm_zone;
};

static_assert(sizeof(btm) == 56, "bionic x86_64 struct tm is 56 bytes");

btm *gmtime_r(const int64_t *t, btm *r);
btm *gmtime(const int64_t *t);
btm *localtime_r(const int64_t *t, btm *r);
btm *localtime(const int64_t *t);
int64_t mktime(btm *t);
int64_t timegm(btm *t);
char *asctime_r(const btm *t, char *buf);
char *asctime(const btm *t);
size_t strftime(char *s, size_t max, const char *fmt, const btm *t);
size_t strftime_l(char *s, size_t max, const char *fmt, const btm *t, void *loc);

}
}
