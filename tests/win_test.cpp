#include <libc_shim.h>
#include <libc_shim_abi.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#define SV __attribute__((sysv_abi))

static int fails = 0;
static std::map<std::string, void *> syms;

#define CHECK(c) do { if (!(c)) { printf("TESTFAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

template <typename F> static F sym(const char *name) {
    auto it = syms.find(name);
    if (it == syms.end() || !it->second) {
        printf("TESTFAIL missing symbol %s\n", name);
        fails++;
        return nullptr;
    }
    return reinterpret_cast<F>(it->second);
}

static int SV cmp_int(const void *a, const void *b) {
    return *(const int *) a - *(const int *) b;
}

static void *SV worker(void *a) {
    *(int *) a = 99;
    return (void *) 7;
}

struct bev {
    uint32_t events;
    uint64_t data;
} __attribute__((packed));

static uint64_t jb[16];
static volatile int stage = 0;

__attribute__((noinline)) static void do_jump(void (SV *lj)(void *, int)) {
    lj(jb, 5);
}

static void test_printf() {
    auto f = sym<int (SV *)(char *, size_t, const char *, ...)>("snprintf");
    if (!f) return;
    char b[160] = {};
    int n = f(b, sizeof(b), "%d|%s|%.2f|%ld|%lu|%c", 42, "hi", 3.14159, 5000000000LL, 6000000000ULL, 'z');
    CHECK(n == 34);
    CHECK(std::string(b) == "42|hi|3.14|5000000000|6000000000|z");
    f(b, sizeof(b), "%.2Lf|%d", 2.5L, 7);
    CHECK(std::string(b) == "2.50|7");
    f(b, sizeof(b), "%2$s %1$d", 5, "x");
    CHECK(std::string(b) == "x 5");
    f(b, sizeof(b), "%3$*1$.*2$f|", 8, 2, 3.14159);
    CHECK(std::string(b) == "    3.14|");
    auto sw = sym<int (SV *)(char32_t *, size_t, const char32_t *, ...)>("swprintf");
    if (sw) {
        char32_t wb[32] = {};
        int wn = sw(wb, 32, U"%d|%s|%.1f|%ld", 42, "h\xC3\xA9", 2.5, 5000000000LL);
        CHECK(wn == 20);
        CHECK(std::u32string(wb) == std::u32string(U"42|h\u00e9|2.5|5000000000"));
        char32_t sb[4] = {};
        CHECK(sw(sb, 4, U"%d", 12345) == -1);
        CHECK(std::u32string(sb) == std::u32string(U"123"));
        CHECK(sw(wb, 32, U"%ls", wb) == -1);
    }
    auto sc = sym<int (SV *)(const char *, const char *, ...)>("sscanf");
    if (!sc) return;
    int a = 0;
    double d = 0;
    long long l = 0;
    int r = sc("12 3.5 99999999999", "%d %lf %ld", &a, &d, &l);
    CHECK(r == 3 && a == 12 && d == 3.5 && l == 99999999999LL);
}

static void test_wchar() {
    auto wl = sym<size_t (SV *)(const char32_t *)>("wcslen");
    auto mb = sym<size_t (SV *)(char32_t *, const char **, size_t, void *)>("mbsrtowcs");
    auto wm = sym<size_t (SV *)(char *, const char32_t **, size_t, void *)>("wcsrtombs");
    auto tu = sym<uint32_t (SV *)(uint32_t)>("towupper");
    auto sp = sym<int (SV *)(uint32_t)>("iswspace");
    auto ts = sym<long long (SV *)(const char32_t *, char32_t **, int)>("wcstol");
    auto cp = sym<int (SV *)(const char32_t *, const char32_t *)>("wcscmp");
    if (!wl || !mb || !wm || !tu || !sp || !ts || !cp) return;
    const char32_t *w = U"h\u00e9\u20ac\U0001F600";
    CHECK(wl(w) == 4);
    char nb[32] = {};
    const char32_t *p = w;
    CHECK(wm(nb, &p, sizeof(nb), nullptr) == 10 && p == nullptr);
    CHECK(std::string(nb) == "h\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80");
    char32_t wb[8] = {};
    const char *m = nb;
    CHECK(mb(wb, &m, 8, nullptr) == 4 && cp(wb, w) == 0);
    CHECK(tu(U'a') == U'A' && tu(0x1F600) == 0x1F600);
    CHECK(sp(U' ') != 0 && sp(0x1F600) == 0);
    char32_t *e = nullptr;
    CHECK(ts(U"5000000000x", &e, 10) == 5000000000LL && e && *e == U'x');
}

static void test_fcntl_fs() {
    auto fc = sym<int (SV *)(int, int, void *)>("fcntl");
    auto fs = sym<int (SV *)(int, void *)>("fstatfs");
    if (!fc || !fs) return;
    const char *path = "shim_fcntl_test.tmp";
    int fd = _open(path, _O_CREAT | _O_RDWR | _O_BINARY, 0600);
    int fd2 = _open(path, _O_RDWR | _O_BINARY, 0600);
    CHECK(fd >= 0 && fd2 >= 0);
    if (fd < 0 || fd2 < 0) return;
    int d = fc(fd, 0, (void *) (intptr_t) 10);
    CHECK(d >= 10);
    if (d >= 0) _close(d);
    struct { int16_t t; int16_t w; int64_t s; int64_t l; int32_t pid; } a = {1, 0, 0, 10, 0}, b = a;
    CHECK(fc(fd, 6, &a) == 0);
    CHECK(fc(fd2, 6, &b) == -1);
    a.t = 2;
    CHECK(fc(fd, 6, &a) == 0);
    CHECK(fc(fd2, 6, &b) == 0);
    alignas(8) unsigned char st[120];
    memset(st, 0xAA, sizeof(st));
    CHECK(fs(fd, st) == 0);
    CHECK(*(uint64_t *) (st + 8) > 0 && *(uint64_t *) (st + 16) > 0);
    _close(fd);
    _close(fd2);
    remove(path);
}

static void test_long() {
    auto f = sym<long long (SV *)(const char *, char **, int)>("strtol");
    if (f) CHECK(f("4294967296", nullptr, 10) == 4294967296LL);
}

static void test_qsort() {
    auto f = sym<void (SV *)(void *, size_t, size_t, int (SV *)(const void *, const void *))>("qsort");
    if (!f) return;
    int v[6] = {5, 3, 9, 1, 7, 2};
    f(v, 6, sizeof(int), cmp_int);
    CHECK(v[0] == 1 && v[1] == 2 && v[2] == 3 && v[3] == 5 && v[4] == 7 && v[5] == 9);
}

static void test_time() {
    auto g = sym<void *(SV *)(const long long *, void *)>("gmtime_r");
    if (!g) return;
    alignas(8) unsigned char tm[64];
    memset(tm, 0xAA, sizeof(tm));
    long long t = 0;
    void *r = g(&t, tm);
    CHECK(r == tm);
    int *ints = (int *) tm;
    CHECK(ints[5] == 70 && ints[3] == 1 && ints[4] == 0);
    CHECK(*(int64_t *) (tm + 40) == 0);
    const char *zone = *(const char **) (tm + 48);
    CHECK(zone && strcmp(zone, "GMT") == 0);
    auto sf = sym<size_t (SV *)(char *, size_t, const char *, const void *)>("strftime");
    if (!sf) return;
    char b[32] = {};
    sf(b, sizeof(b), "%Y-%m-%d", tm);
    CHECK(std::string(b) == "1970-01-01");
}

static void test_setjmp() {
    auto sj = sym<int (SV *)(void *)>("setjmp");
    auto lj = sym<void (SV *)(void *, int)>("longjmp");
    if (!sj || !lj) return;
    volatile int r = sj(jb);
    if (r == 0) {
        stage = 1;
        do_jump(lj);
        stage = 2;
    }
    CHECK(r == 5 && stage == 1);
}

static void test_epoll() {
    auto efd = sym<int (SV *)(unsigned int, int)>("eventfd");
    auto wr = sym<long long (SV *)(int, const void *, size_t)>("write");
    auto rd = sym<long long (SV *)(int, void *, size_t)>("read");
    auto ec = sym<int (SV *)(int)>("epoll_create1");
    auto ectl = sym<int (SV *)(int, int, int, bev *)>("epoll_ctl");
    auto ew = sym<int (SV *)(int, bev *, int, int)>("epoll_wait");
    auto cl = sym<int (SV *)(int)>("close");
    if (!efd || !wr || !rd || !ec || !ectl || !ew || !cl) return;
    int fd = efd(0, 0x800);
    CHECK(fd > 0);
    int ep = ec(0);
    CHECK(ep > 0);
    bev ev = {1, 77};
    CHECK(ectl(ep, 1, fd, &ev) == 0);
    bev out = {};
    CHECK(ew(ep, &out, 1, 50) == 0);
    uint64_t v = 1;
    CHECK(wr(fd, &v, 8) == 8);
    CHECK(ew(ep, &out, 1, 1000) == 1);
    CHECK(out.data == 77 && (out.events & 1));
    uint64_t got = 0;
    CHECK(rd(fd, &got, 8) == 8 && got == 1);
    CHECK(ew(ep, &out, 1, 50) == 0);
    CHECK(cl(fd) == 0);
    CHECK(cl(ep) == 0);
}

static void test_misc() {
    auto gi = sym<int (SV *)(void **)>("getifaddrs");
    auto fi = sym<void (SV *)(void *)>("freeifaddrs");
    if (gi && fi) {
        void *p = nullptr;
        CHECK(gi(&p) == 0);
        CHECK(p != nullptr);
        fi(p);
    }
    auto sv = sym<int (SV *)(const char *, void *)>("statvfs");
    if (sv) {
        uint64_t buf[16] = {};
        CHECK(sv(".", buf) == 0);
        CHECK(buf[0] > 0 && buf[2] > 0);
    }
    auto op = sym<int (SV *)(const char *, int, ...)>("open");
    auto er = sym<int *(SV *)()>("__errno");
    if (op && er) {
        int fd = op("definitely_missing_file.xyz", 0);
        CHECK(fd == -1);
        CHECK(*er() == 2);
    }
}

static void test_pthread() {
    auto pc = sym<int (SV *)(uint64_t *, const void *, void *(SV *)(void *), void *)>("pthread_create");
    auto pj = sym<int (SV *)(uint64_t, void **)>("pthread_join");
    if (!pc || !pj) return;
    uint64_t th = 0;
    int val = 0;
    CHECK(pc(&th, nullptr, worker, &val) == 0);
    void *ret = nullptr;
    CHECK(pj(th, &ret) == 0);
    CHECK(val == 99 && ret == (void *) 7);
}

namespace abi = shim::abi;

struct SI4 { int a; };
struct SI8 { int a, b; };
struct SI16 { long long a, b; };
struct SF8 { float x, y; };
struct SBig { long long a, b, c; };

namespace shim::abi {
template <> inline constexpr bool int_struct_v<SI4> = true;
template <> inline constexpr bool int_struct_v<SI8> = true;
template <> inline constexpr bool int_struct_v<SI16> = true;
}

struct SF16 { double x, y; };
struct SF4x { float a, b, c, d; };
struct SIF { long long a; double b; };
struct SFI { double a; long long b; };
struct SUnk { float a; int b; };

namespace shim::abi {
template <> inline constexpr bool sse_struct_v<SF8> = true;
template <> inline constexpr bool sse_struct_v<SF16> = true;
template <> inline constexpr bool sse_struct_v<SF4x> = true;
template <> inline constexpr int sysv_sse_mask_v<SIF> = 2;
template <> inline constexpr int sysv_sse_mask_v<SFI> = 1;
}

static SI16 SHIM_MS_ABI e_si16(SI16 a, int n) { return SI16{a.a + n, a.b * 2}; }
static SF16 SHIM_MS_ABI e_sf16(SF16 a, double d) { return SF16{a.x + d, a.y * 2}; }
static SF4x SHIM_MS_ABI e_sf4(SF4x a, float d) { return SF4x{a.a + d, a.b + d, a.c * 2, a.d * 3}; }
static SIF SHIM_MS_ABI e_sif(SIF a, int n) { return SIF{a.a + n, a.b * 2}; }
static SFI SHIM_MS_ABI e_sfi(SFI a, SIF b) { return SFI{a.a + b.b, a.b + b.a}; }
static SF8 SHIM_MS_ABI e_sf8(SF8 a, SF8 b) { return SF8{a.x + b.x, a.y * b.y}; }
static SI8 SHIM_MS_ABI e_si8(SI8 a, SI4 b) { return SI8{a.a + b.a, a.b * 2}; }
static double SHIM_MS_ABI e_fpover(double a, double b, double c, double d, double e, double f, double g, double h, SF8 s, SF16 t) { return a + b + c + d + e + f + g + h + s.x + s.y + t.x + t.y; }
static long long SHIM_MS_ABI e_gpover(long long a, long long b, long long c, long long d, long long e, SI16 s, SIF t, int z) { return a + b + c + d + e + s.a + s.b + t.a + (long long) t.b + z; }
static long long SHIM_MS_ABI e_mixarg(SIF a, SFI b, SI16 c, SF16 d, int z) { return a.a + (long long) a.b + (long long) b.a + b.b + c.a + c.b + (long long) d.x + (long long) d.y + z; }

static void test_struct_e2e() {
    static_assert(abi::all_supported_v<SI16, SI16, int>);
    static_assert(abi::all_supported_v<SF8, SF8, SF8>);
    static_assert(abi::all_supported_v<SF16, SF16, double>);
    static_assert(abi::all_supported_v<SIF, SFI, SIF>);
    static_assert(!abi::all_supported_v<SUnk, int>);
    static_assert(!abi::all_supported_v<int, SUnk>);
    auto f1 = (SI16 (SV *)(SI16, int)) abi::wrap_fwd(&e_si16);
    SI16 r1 = f1(SI16{10, 20}, 5);
    CHECK(r1.a == 15 && r1.b == 40);
    auto f2 = (SF16 (SV *)(SF16, double)) abi::wrap_fwd(&e_sf16);
    SF16 r2 = f2(SF16{1.5, 2.5}, 0.5);
    CHECK(r2.x == 2.0 && r2.y == 5.0);
    auto f3 = (SF4x (SV *)(SF4x, float)) abi::wrap_fwd(&e_sf4);
    SF4x r3 = f3(SF4x{1, 2, 3, 4}, 0.5f);
    CHECK(r3.a == 1.5f && r3.b == 2.5f && r3.c == 6.f && r3.d == 12.f);
    auto f4 = (SIF (SV *)(SIF, int)) abi::wrap_fwd(&e_sif);
    SIF r4 = f4(SIF{7, 1.25}, 3);
    CHECK(r4.a == 10 && r4.b == 2.5);
    auto f5 = (SFI (SV *)(SFI, SIF)) abi::wrap_fwd(&e_sfi);
    SFI r5 = f5(SFI{1.5, 100}, SIF{4, 2.0});
    CHECK(r5.a == 3.5 && r5.b == 104);
    auto f6 = (SF8 (SV *)(SF8, SF8)) abi::wrap_fwd(&e_sf8);
    SF8 r6 = f6(SF8{1.f, 2.f}, SF8{3.f, 4.f});
    CHECK(r6.x == 4.f && r6.y == 8.f);
    auto f7 = (SI8 (SV *)(SI8, SI4)) abi::wrap_fwd(&e_si8);
    SI8 r7 = f7(SI8{4, 5}, SI4{6});
    CHECK(r7.a == 10 && r7.b == 10);
    auto f8 = (double (SV *)(double, double, double, double, double, double, double, double, SF8, SF16)) abi::wrap_fwd(&e_fpover);
    CHECK(f8(1, 2, 3, 4, 5, 6, 7, 8, SF8{10.f, 20.f}, SF16{100, 200}) == 36 + 30 + 300);
    auto f9 = (long long (SV *)(long long, long long, long long, long long, long long, SI16, SIF, int)) abi::wrap_fwd(&e_gpover);
    CHECK(f9(1, 2, 3, 4, 5, SI16{100, 200}, SIF{1000, 3.0}, 7) == 15 + 300 + 1000 + 3 + 7);
    auto f10 = (long long (SV *)(SIF, SFI, SI16, SF16, int)) abi::wrap_fwd(&e_mixarg);
    CHECK(f10(SIF{1, 2.0}, SFI{3.0, 4}, SI16{5, 6}, SF16{7.0, 8.0}, 9) == 1 + 2 + 3 + 4 + 5 + 6 + 7 + 8 + 9);
}

static SI8 h_i8(SI4 a, SI8 b, int c) { return SI8{a.a + b.a, b.b + c}; }
static SI4 h_i4(SI16 a, int z) { return SI4{(int) (a.a + a.b + z)}; }
static SBig h_big(SBig a, int n, SBig b) { return SBig{a.a + b.a + n, a.b + b.b, a.c + b.c}; }
static long long h_mix(int a, SI16 b, SBig c, long long d) { return a + b.a + b.b + c.a + c.b + c.c + d; }

static SI8 SV g_i8(SI8 a, int n) { return SI8{a.a + n, a.b * 2}; }
static SF8 SV g_f8(SF8 f, double d) { return SF8{f.x + (float) d, f.y * 2}; }
static SBig SV g_big(SI16 a, SBig b, int n) { return SBig{a.a + n, a.b + b.a, b.b + b.c}; }
static long long SV g_sum(int a, SBig b, SI16 c, SI8 d, int e, int f) { return a + b.a + b.b + b.c + c.a + c.b + d.a + d.b + e + f; }

static void test_struct_abi() {
    static_assert(abi::all_supported_v<SI8, SI4, SI8, int>);
    static_assert(abi::all_supported_v<SBig, SBig, int, SBig>);
    static_assert(abi::all_supported_v<SF8, int>);
    static_assert(abi::all_supported_v<SI16, int>);
    static_assert(abi::all_supported_v<void, void *, int, double>);
    {
        abi::stub_ctx c{nullptr, (void *) &h_i8};
        abi::sysv_regs r{};
        r.gp[0] = 10;
        r.gp[1] = ((uint64_t) 7 << 32) | 5;
        r.gp[2] = 100;
        abi::fwd_dispatch<SI8, SI4, SI8, int>(&c, &r);
        SI8 o;
        memcpy(&o, &r.ret_gp, 8);
        CHECK(o.a == 15 && o.b == 107);
    }
    {
        abi::stub_ctx c{nullptr, (void *) &h_i4};
        abi::sysv_regs r{};
        r.gp[0] = 1000;
        r.gp[1] = 2000;
        r.gp[2] = 3;
        abi::fwd_dispatch<SI4, SI16, int>(&c, &r);
        SI4 o;
        memcpy(&o, &r.ret_gp, 4);
        CHECK(o.a == 3003);
    }
    {
        abi::stub_ctx c{nullptr, (void *) &h_big};
        SBig out{};
        uint64_t st[6] = {1, 2, 3, 10, 20, 30};
        abi::sysv_regs r{};
        r.gp[0] = (uint64_t) (uintptr_t) &out;
        r.gp[1] = 4;
        r.stack = st;
        abi::fwd_dispatch<SBig, SBig, int, SBig>(&c, &r);
        CHECK(out.a == 15 && out.b == 22 && out.c == 33 && r.ret_gp == (uint64_t) (uintptr_t) &out);
    }
    {
        abi::stub_ctx c{nullptr, (void *) &h_mix};
        uint64_t st[3] = {1, 2, 3};
        abi::sysv_regs r{};
        r.gp[0] = 1;
        r.gp[1] = 10;
        r.gp[2] = 20;
        r.gp[3] = 1000;
        r.stack = st;
        abi::fwd_dispatch<long long, int, SI16, SBig, long long>(&c, &r);
        CHECK((long long) r.ret_gp == 1 + 10 + 20 + 1 + 2 + 3 + 1000);
    }
    {
        abi::stub_ctx c{nullptr, (void *) &g_i8};
        abi::ms_regs r{};
        r.gp[0] = ((uint64_t) 6 << 32) | 4;
        r.gp[1] = 10;
        abi::rev_dispatch<SI8, SI8, int>(&c, &r);
        SI8 o;
        memcpy(&o, &r.ret_gp, 8);
        CHECK(o.a == 14 && o.b == 12);
    }
    {
        abi::stub_ctx c{nullptr, (void *) &g_f8};
        abi::ms_regs r{};
        float xy[2] = {1.5f, 3.f};
        memcpy(&r.gp[0], xy, 8);
        double d = 2.0;
        memcpy(&r.fp[1], &d, 8);
        abi::rev_dispatch<SF8, SF8, double>(&c, &r);
        SF8 o;
        memcpy(&o, &r.ret_gp, 8);
        CHECK(o.x == 3.5f && o.y == 6.f);
    }
    {
        abi::stub_ctx c{nullptr, (void *) &g_big};
        abi::ms_regs r{};
        SBig out{};
        SI16 a{100, 200};
        SBig b{1, 2, 3};
        r.gp[0] = (uint64_t) (uintptr_t) &out;
        r.gp[1] = (uint64_t) (uintptr_t) &a;
        r.gp[2] = (uint64_t) (uintptr_t) &b;
        r.gp[3] = 7;
        abi::rev_dispatch<SBig, SI16, SBig, int>(&c, &r);
        CHECK(out.a == 107 && out.b == 201 && out.c == 5 && r.ret_gp == (uint64_t) (uintptr_t) &out);
    }
    {
        abi::stub_ctx c{nullptr, (void *) &g_sum};
        abi::ms_regs r{};
        SBig b{1, 2, 3};
        SI16 cc{10, 20};
        uint64_t st[2] = {5, 6};
        r.gp[0] = 1;
        r.gp[1] = (uint64_t) (uintptr_t) &b;
        r.gp[2] = (uint64_t) (uintptr_t) &cc;
        r.gp[3] = ((uint64_t) 40 << 32) | 30;
        r.stack = st;
        abi::rev_dispatch<long long, int, SBig, SI16, SI8, int, int>(&c, &r);
        CHECK((long long) r.ret_gp == 1 + 1 + 2 + 3 + 10 + 20 + 30 + 40 + 5 + 6);
    }
}

static void test_stubs() {
    auto fm = sym<int (SV *)(const char *, const char *, int)>("fnmatch");
    if (fm) {
        CHECK(fm("*.txt", "a.txt", 0) == 0);
        CHECK(fm("a?c", "abd", 0) == 1);
        CHECK(fm("[a-c]x", "bx", 0) == 0);
        CHECK(fm("*/b", "a/b", 2) == 0);
        CHECK(fm("*", "a/b", 2) == 1);
        CHECK(fm("*", ".h", 4) == 1);
    }
    auto sp = sym<char *(SV *)(const char *, const char *, void *)>("strptime");
    if (sp) {
        alignas(8) unsigned char tm[64];
        memset(tm, 0, sizeof(tm));
        const char *s = "2024-02-29 13:45:10";
        char *e = sp(s, "%Y-%m-%d %H:%M:%S", tm);
        CHECK(e == s + 19);
        int *t = (int *) tm;
        CHECK(t[5] == 124 && t[4] == 1 && t[3] == 29 && t[2] == 13 && t[1] == 45 && t[0] == 10);
        CHECK(t[6] == 4 && t[7] == 59);
        CHECK(sp("x", "%Y", tm) == nullptr);
    }
    auto sf = sym<int (SV *)(int, int, long long *, size_t)>("sendfile");
    auto oa = sym<int (SV *)(int, const char *, int, ...)>("openat");
    int in = _open("wt_in.tmp", _O_RDWR | _O_CREAT | _O_TRUNC | _O_BINARY, 0600);
    int out = _open("wt_out.tmp", _O_RDWR | _O_CREAT | _O_TRUNC | _O_BINARY, 0600);
    CHECK(in >= 0 && out >= 0);
    if (sf && in >= 0 && out >= 0) {
        CHECK(_write(in, "0123456789", 10) == 10);
        _lseek(in, 0, SEEK_SET);
        long long off = 2;
        CHECK(sf(out, in, &off, 5) == 5);
        CHECK(off == 7);
        CHECK(_lseek(in, 0, SEEK_CUR) == 0);
        char b[8] = {};
        _lseek(out, 0, SEEK_SET);
        CHECK(_read(out, b, 8) == 5);
        CHECK(memcmp(b, "23456", 5) == 0);
    }
    if (oa) {
        int fd = oa(-100, "wt_in.tmp", 0);
        CHECK(fd >= 0);
        if (fd >= 0) _close(fd);
        CHECK(oa(5, "relative_name", 0) == -1);
    }
    if (in >= 0) _close(in);
    if (out >= 0) _close(out);
    remove("wt_in.tmp");
    remove("wt_out.tmp");
    auto spr = sym<int (SV *)(int, int, int, int *)>("socketpair");
    auto snd = sym<long long (SV *)(int, const void *, size_t, int)>("send");
    auto fc = sym<int (SV *)(int, int, void *)>("fcntl");
    auto io = sym<int (SV *)(int, int, void *)>("ioctl");
    auto cl = sym<int (SV *)(int)>("close");
    if (spr && snd && fc && io && cl) {
        int sv[2] = {-1, -1};
        CHECK(spr(1, 1, 0, sv) == 0);
        CHECK(fc(sv[1], 4, (void *) 04000) == 0);
        CHECK(snd(sv[0], "abc", 3, 0) == 3);
        int n = 0;
        for (int i = 0; i < 100 && n != 3; i++) {
            io(sv[1], 0x541B, &n);
            if (n != 3) Sleep(10);
        }
        CHECK(n == 3);
        cl(sv[0]);
        cl(sv[1]);
    }
    auto pr = sym<int (SV *)(int, int, int)>("setpriority");
    if (pr) CHECK(pr(0, 0, 0) == 0);
}

struct raw_stat {
    uint64_t st_dev;
    uint64_t st_ino;
    uint64_t st_nlink;
    uint32_t st_mode;
    uint32_t st_uid;
    uint32_t st_gid;
    uint32_t __pad0;
    uint64_t st_rdev;
    int64_t st_size;
    int64_t st_blksize;
    int64_t st_blocks;
    int64_t atime_s, atime_ns;
    int64_t mtime_s, mtime_ns;
    int64_t ctime_s, ctime_ns;
    int64_t __pad3[3];
};

struct raw_dirent {
    uint64_t d_ino;
    int64_t d_off;
    uint16_t d_reclen;
    uint8_t d_type;
} __attribute__((packed));

static void test_raw_syscall() {
    using raw_fn = int64_t (SV *)(int64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    auto raw = sym<raw_fn>("mcpelauncher_raw_syscall");
    if (!raw) return;
    CHECK(raw(39, 0, 0, 0, 0, 0, 0) > 0);
    int64_t ts[2] = {};
    CHECK(raw(228, 1, (uintptr_t) ts, 0, 0, 0, 0) == 0);
    CHECK(ts[0] > 0 && ts[1] >= 0 && ts[1] < 1000000000LL);
    CHECK(raw(9999, 0, 0, 0, 0, 0, 0) == -38);
    CHECK(raw(257, (uint64_t) (int64_t) -100, (uintptr_t) "shim_raw_missing.tmp", 0, 0, 0, 0) == -2);

    const char *fpath = "shim_raw_file.tmp";
    remove(fpath);
    int fd = (int) raw(257, (uint64_t) (int64_t) -100, (uintptr_t) fpath,
                       (uint64_t) (0100 | 01000 | 2), 0600, 0, 0);
    CHECK(fd >= 0);
    if (fd >= 0) {
        CHECK(_write(fd, "hello", 5) == 5);
        CHECK(raw(8, (uint64_t) fd, 0, SEEK_SET, 0, 0, 0) == 0);
        char buf[8] = {};
        CHECK(raw(0, (uint64_t) fd, (uintptr_t) buf, 5, 0, 0, 0) == 5);
        CHECK(memcmp(buf, "hello", 5) == 0);
        raw_stat st = {};
        CHECK(raw(5, (uint64_t) fd, (uintptr_t) &st, 0, 0, 0, 0) == 0);
        CHECK((st.st_mode & 0170000) == 0100000 && st.st_size == 5);
        uint64_t fsb[16] = {};
        CHECK(raw(138, (uint64_t) fd, (uintptr_t) fsb, 0, 0, 0, 0) == 0);
        CHECK(fsb[1] > 0);
        CHECK(raw(3, (uint64_t) fd, 0, 0, 0, 0, 0) == 0);
    }
    remove(fpath);
    CHECK(raw(0, (uint64_t) -1, (uintptr_t) ts, 1, 0, 0, 0) == -9);

    const char *dir = "shim_raw_dir";
    DeleteFileA("shim_raw_dir\\a.txt");
    DeleteFileA("shim_raw_dir\\b.txt");
    RemoveDirectoryA(dir);
    CHECK(CreateDirectoryA(dir, nullptr) != 0);
    int af = _open("shim_raw_dir\\a.txt", _O_CREAT | _O_WRONLY | _O_TRUNC | _O_BINARY, 0600);
    int bf = _open("shim_raw_dir\\b.txt", _O_CREAT | _O_WRONLY | _O_TRUNC | _O_BINARY, 0600);
    CHECK(af >= 0 && bf >= 0);
    if (af >= 0) _close(af);
    if (bf >= 0) _close(bf);

    int dfd = (int) raw(257, (uint64_t) (int64_t) -100, (uintptr_t) dir, 0x10000, 0, 0, 0);
    CHECK(dfd >= 0);
    int dfd2 = (int) raw(257, (uint64_t) (int64_t) -100, (uintptr_t) dir, 0x90000, 0, 0, 0);
    CHECK(dfd2 >= 0);
    if (dfd2 >= 0) CHECK(raw(3, (uint64_t) dfd2, 0, 0, 0, 0, 0) == 0);
    if (dfd >= 0) {
        raw_stat st = {};
        CHECK(raw(5, (uint64_t) dfd, (uintptr_t) &st, 0, 0, 0, 0) == 0);
        CHECK((st.st_mode & 0170000) == 0040000);
        uint64_t fsb[16] = {};
        CHECK(raw(138, (uint64_t) dfd, (uintptr_t) fsb, 0, 0, 0, 0) == 0);
        CHECK(fsb[1] > 0);
        char b = 0;
        CHECK(raw(0, (uint64_t) dfd, (uintptr_t) &b, 1, 0, 0, 0) == -21);
        alignas(8) unsigned char dbuf[4200] = {};
        int64_t n = raw(217, (uint64_t) dfd, (uintptr_t) dbuf, sizeof(dbuf), 0, 0, 0);
        CHECK(n > 0);
        bool dot = false, dotdot = false, a = false, bfnd = false;
        int64_t off = 0;
        while (n > 0 && off < n) {
            auto *de = (raw_dirent *) (dbuf + off);
            CHECK(de->d_reclen >= 24 && de->d_reclen % 8 == 0);
            CHECK(off + de->d_reclen <= n);
            CHECK(de->d_off > off);
            const char *nm = (const char *) de + sizeof(raw_dirent);
            CHECK(memchr(nm, 0, de->d_reclen - sizeof(raw_dirent)) != nullptr);
            if (strcmp(nm, ".") == 0) { dot = true; CHECK(de->d_type == 4); }
            else if (strcmp(nm, "..") == 0) { dotdot = true; CHECK(de->d_type == 4); }
            else if (strcmp(nm, "a.txt") == 0) { a = true; CHECK(de->d_type == 8); }
            else if (strcmp(nm, "b.txt") == 0) { bfnd = true; CHECK(de->d_type == 8); }
            off += de->d_reclen;
        }
        CHECK(off == n && dot && dotdot && a && bfnd);
        CHECK(raw(217, (uint64_t) dfd, (uintptr_t) dbuf, sizeof(dbuf), 0, 0, 0) == 0);
        CHECK(raw(8, (uint64_t) dfd, 0, SEEK_SET, 0, 0, 0) == 0);
        CHECK(raw(8, (uint64_t) dfd, 0, SEEK_CUR, 0, 0, 0) == 0);
        n = raw(217, (uint64_t) dfd, (uintptr_t) dbuf, sizeof(dbuf), 0, 0, 0);
        CHECK(n > 0);
        CHECK(raw(3, (uint64_t) dfd, 0, 0, 0, 0, 0) == 0);
    }
    DeleteFileA("shim_raw_dir\\a.txt");
    DeleteFileA("shim_raw_dir\\b.txt");
    RemoveDirectoryA(dir);
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    for (auto &s : shim::get_shimmed_symbols())
        syms[s.name] = s.value;
    printf("symbols: %zu\n", syms.size());
    test_printf();
    test_wchar();
    test_long();
    test_fcntl_fs();
    test_qsort();
    test_time();
    test_setjmp();
    test_epoll();
    test_misc();
    test_pthread();
    test_stubs();
    test_raw_syscall();
    test_struct_abi();
    test_struct_e2e();
    if (fails)
        printf("TESTFAIL total %d\n", fails);
    else
        printf("TESTOK\n");
    return fails != 0;
}
