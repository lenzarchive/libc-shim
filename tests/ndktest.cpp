#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#define X extern "C" __attribute__((visibility("default"))) int

struct Base {
    virtual ~Base() {}
    virtual int v() const { return 1; }
};
struct Derived : Base {
    int v() const override { return 2; }
};
struct MyErr : std::runtime_error {
    int code;
    MyErr(const char *m, int c) : std::runtime_error(m), code(c) {}
};

static std::string g_static = "init";

X ndk_static() {
    return g_static == "init" ? 0 : 1;
}

X ndk_strings() {
    std::vector<std::string> v{"pear", "apple", "fig", "banana"};
    std::sort(v.begin(), v.end());
    std::string j;
    for (auto &s : v) {
        if (!j.empty())
            j += ",";
        j += s;
    }
    if (j != "apple,banana,fig,pear")
        return 1;
    std::map<std::string, int> m;
    std::unordered_map<std::string, int> um;
    for (size_t i = 0; i < v.size(); i++) {
        m[v[i]] = (int) i;
        um[v[i]] = (int) i * 2;
    }
    if (m.size() != 4 || m["fig"] != 2 || um["fig"] != 4)
        return 2;
    std::string big(1000, 'x');
    big += "end";
    if (big.size() != 1003 || big.find("end") != 1000)
        return 3;
    return 0;
}

X ndk_smart() {
    std::unique_ptr<Base> p(new Derived);
    if (p->v() != 2 || !dynamic_cast<Derived *>(p.get()))
        return 1;
    auto sp = std::make_shared<int>(5);
    auto sp2 = sp;
    if (sp.use_count() != 2)
        return 2;
    std::function<int(int)> f = [sp](int x) { return x + *sp; };
    if (f(10) != 15)
        return 3;
    return 0;
}

X ndk_numeric() {
    if (std::to_string(42) != "42")
        return 1;
    if (std::stoi("123") != 123)
        return 2;
    if (std::stod("2.5") != 2.5)
        return 3;
    char b[32];
    snprintf(b, sizeof(b), "%.2f|%d", 3.14159, 7);
    if (std::string(b) != "3.14|7")
        return 4;
    if (std::stoll("4000000000") != 4000000000LL)
        return 5;
    return 0;
}

X ndk_time() {
    auto a = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    auto d = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - a).count();
    return d >= 5 && d < 2000 ? 0 : 1;
}

X ndk_eh() {
    try {
        throw std::runtime_error("boom");
    } catch (const std::exception &e) {
        if (std::string(e.what()) != "boom")
            return 1;
    }
    try {
        throw MyErr("my", 42);
    } catch (const std::runtime_error &e) {
        auto *m = dynamic_cast<const MyErr *>(&e);
        if (!m || m->code != 42)
            return 2;
    }
    try {
        throw 7;
    } catch (int x) {
        if (x != 7)
            return 3;
    }
    try {
        try {
            throw std::logic_error("inner");
        } catch (...) {
            throw;
        }
    } catch (const std::logic_error &e) {
        if (std::string(e.what()) != "inner")
            return 4;
    }
    try {
        std::vector<int> v;
        (void) v.at(5);
    } catch (const std::out_of_range &) {
        return 0;
    }
    return 5;
}

X ndk_thread() {
    std::atomic<int> n{0};
    std::mutex m;
    int total = 0;
    std::vector<std::thread> ts;
    for (int i = 0; i < 4; i++)
        ts.emplace_back([&] {
            for (int k = 0; k < 100; k++) {
                std::lock_guard<std::mutex> g(m);
                total++;
                n++;
            }
        });
    for (auto &t : ts)
        t.join();
    return total == 400 && n == 400 ? 0 : 1;
}

X ndk_stream() {
    std::ostringstream os;
    os << 12 << ":" << 3.5 << ":" << std::string("s");
    if (os.str() != "12:3.5:s")
        return 1;
    std::istringstream is("7 8");
    int a = 0, b = 0;
    is >> a >> b;
    return a == 7 && b == 8 ? 0 : 2;
}

static thread_local int g_tl = 5;
static thread_local std::string g_tl_str = "tls";
X ndk_tls() {
    g_tl++;
    int a = g_tl;
    int b = 0;
    size_t c = 0;
    std::thread t([&] {
        b = g_tl;
        g_tl_str += "x";
        c = g_tl_str.size();
    });
    t.join();
    return (a == 6 && b == 5 && c == 4 && g_tl_str.size() == 3) ? 0 : 1;
}
