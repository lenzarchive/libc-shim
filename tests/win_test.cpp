#include <libc_shim.h>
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
    CHECK(n == 33);
    CHECK(std::string(b) == "42|hi|3.14|5000000000|6000000000|z");
    auto sc = sym<int (SV *)(const char *, const char *, ...)>("sscanf");
    if (!sc) return;
    int a = 0;
    double d = 0;
    long long l = 0;
    int r = sc("12 3.5 99999999999", "%d %lf %ld", &a, &d, &l);
    CHECK(r == 3 && a == 12 && d == 3.5 && l == 99999999999LL);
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

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    for (auto &s : shim::get_shimmed_symbols())
        syms[s.name] = s.value;
    printf("symbols: %zu\n", syms.size());
    test_printf();
    test_long();
    test_qsort();
    test_time();
    test_setjmp();
    test_epoll();
    test_misc();
    test_pthread();
    if (fails)
        printf("TESTFAIL total %d\n", fails);
    else
        printf("TESTOK\n");
    return fails != 0;
}
