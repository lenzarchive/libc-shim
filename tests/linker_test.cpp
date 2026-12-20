#include <csignal>
#include <libc_shim.h>
#include <libc_shim_abi.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <windows.h>
#include "libtest_so.h"
#include "ehtest_so.h"

#define SV __attribute__((sysv_abi))

extern "C" {
void *__loader_dlopen(const char *filename, int flags, const void *caller_addr);
void *__loader_dlsym(void *handle, const char *symbol, const void *caller_addr);
char *__loader_dlerror();
struct dl_phdr_info;
int __loader_dl_iterate_phdr(int (*cb)(struct dl_phdr_info *, size_t, void *), void *data);
int __loader_dlclose(void *handle);
}

namespace linker {
void init();
void *load_library(const char *name, const std::unordered_map<std::string, void *> &symbols);
}

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("TESTFAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static const char *volatile cur_step = "start";
#define STEP(s) (cur_step = (s), printf("TESTSTEP %s\n", cur_step))

static LONG WINAPI on_crash(EXCEPTION_POINTERS *e) {
    HMODULE self = GetModuleHandleA(nullptr);
    uintptr_t rip = (uintptr_t) e->ExceptionRecord->ExceptionAddress;
    uintptr_t base = (uintptr_t) self;
    printf("TESTFAIL crash code=0x%lx rip=0x%llx", (unsigned long) e->ExceptionRecord->ExceptionCode, (unsigned long long) rip);
    if (rip >= base && rip < base + 0x10000000)
        printf(" TESTCRASH rva=0x%llx", (unsigned long long) (rip - base));
    if (e->ExceptionRecord->NumberParameters >= 2)
        printf(" info0=%llu addr=0x%llx", (unsigned long long) e->ExceptionRecord->ExceptionInformation[0], (unsigned long long) e->ExceptionRecord->ExceptionInformation[1]);
    printf("\n");
    fflush(stdout);
    ExitProcess(3);
    return EXCEPTION_EXECUTE_HANDLER;
}

static LONG WINAPI on_first_chance(EXCEPTION_POINTERS *e) {
    DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_ILLEGAL_INSTRUCTION && c != EXCEPTION_STACK_OVERFLOW && c != EXCEPTION_PRIV_INSTRUCTION && c != EXCEPTION_IN_PAGE_ERROR && c != EXCEPTION_INT_DIVIDE_BY_ZERO)
        return EXCEPTION_CONTINUE_SEARCH;
    static volatile LONG n = 0;
    if (InterlockedIncrement(&n) > 3)
        return EXCEPTION_CONTINUE_SEARCH;
    uintptr_t rip = (uintptr_t) e->ExceptionRecord->ExceptionAddress;
    MEMORY_BASIC_INFORMATION m;
    uintptr_t ab = VirtualQuery((void *) rip, &m, sizeof(m)) ? (uintptr_t) m.AllocationBase : 0;
    char b[400];
    DWORD w = 0;
    HANDLE so = GetStdHandle(STD_OUTPUT_HANDLE);
    char ib[40] = {};
    if (!IsBadReadPtr((void *) rip, 12))
        for (int i = 0; i < 12; i++)
            snprintf(ib + i * 2, 4, "%02x", ((unsigned char *) rip)[i]);
    int len = snprintf(b, sizeof(b), "TESTNDK CRASH step=%s code=0x%lx rip=0x%llx off=0x%llx info=%llu,0x%llx bytes=%s\n", cur_step, (unsigned long) c, (unsigned long long) rip, (unsigned long long) (ab ? rip - ab : 0), (unsigned long long) (e->ExceptionRecord->NumberParameters >= 1 ? e->ExceptionRecord->ExceptionInformation[0] : 0), (unsigned long long) (e->ExceptionRecord->NumberParameters >= 2 ? e->ExceptionRecord->ExceptionInformation[1] : 0), ib);
    WriteFile(so, b, (DWORD) len, &w, nullptr);
    CONTEXT *x = e->ContextRecord;
    len = snprintf(b, sizeof(b), "TESTNDK REGS rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx rbp=%llx r12=%llx r13=%llx r14=%llx r15=%llx\n", (unsigned long long) x->Rax, (unsigned long long) x->Rbx, (unsigned long long) x->Rcx, (unsigned long long) x->Rdx, (unsigned long long) x->Rsi, (unsigned long long) x->Rdi, (unsigned long long) x->Rbp, (unsigned long long) x->R12, (unsigned long long) x->R13, (unsigned long long) x->R14, (unsigned long long) x->R15);
    WriteFile(so, b, (DWORD) len, &w, nullptr);
    len = snprintf(b, sizeof(b), "TESTNDK STACK");
    int found = 0;
    const uint64_t *sp = (const uint64_t *) x->Rsp;
    for (int i = 0; i < 96 && found < 10; i++) {
        if (IsBadReadPtr(sp + i, 8))
            break;
        uint64_t v = sp[i];
        MEMORY_BASIC_INFORMATION q;
        if (ab && v > ab && VirtualQuery((void *) v, &q, sizeof(q)) && (uintptr_t) q.AllocationBase == ab && q.State == MEM_COMMIT) {
            len += snprintf(b + len, sizeof(b) - (size_t) len, " %llx", (unsigned long long) (v - ab));
            found++;
        }
    }
    len += snprintf(b + len, sizeof(b) - (size_t) len, "\n");
    WriteFile(so, b, (DWORD) len, &w, nullptr);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void on_abort(int) {
    CONTEXT c;
    RtlCaptureContext(&c);
    uintptr_t base = (uintptr_t) GetModuleHandleA(nullptr);
    const uint64_t *sp = (const uint64_t *) c.Rsp;
    printf("TESTABT step=%s", cur_step);
    int found = 0;
    for (int i = 0; i < 400 && found < 14; i++) {
        if (IsBadReadPtr(sp + i, 8))
            break;
        uint64_t v = sp[i];
        if (v > base && v < base + 0x10000000) {
            printf(" %llx", (unsigned long long) (v - base));
            found++;
        }
    }
    printf("\n");
    fflush(stdout);
    ExitProcess(3);
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    signal(SIGABRT, on_abort);
    SetUnhandledExceptionFilter(on_crash);
    AddVectoredExceptionHandler(1, on_first_chance);
    try {
        auto write_file = [](const char *name, const unsigned char *data, size_t n) {
            FILE *f = fopen(name, "wb");
            if (!f)
                return false;
            fwrite(data, 1, n, f);
            fclose(f);
            return true;
        };
        CHECK(write_file("libtest.so", libtest_so, sizeof(libtest_so)));
        STEP("symbols");
        std::unordered_map<std::string, void *> syms;
        for (auto &s : shim::get_shimmed_symbols())
            syms[s.name] = s.value;
        printf("TESTSTEP symbols=%zu\n", syms.size());
        syms["dl_iterate_phdr"] = shim::abi::wrap_fwd(&__loader_dl_iterate_phdr);
        STEP("linker_init");
        linker::init();
        STEP("load_libc");
        linker::load_library("libc.so", syms);
        std::unordered_map<std::string, void *> msyms;
        for (auto &s : shim::get_libm_shimmed_symbols())
            msyms[s.name] = s.value;
        printf("TESTSTEP libm=%zu\n", msyms.size());
        linker::load_library("libm.so", msyms);
        STEP("dlopen");
        void *h = __loader_dlopen("./libtest.so", 2, nullptr);
        if (!h) {
            const char *err = __loader_dlerror();
            printf("TESTFAIL dlopen: %s\n", err ? err : "(null)");
            return 2;
        }
        STEP("dlsym");
        auto entry = (int (SV *)()) __loader_dlsym(h, "test_entry", nullptr);
        auto ctor = (int (SV *)()) __loader_dlsym(h, "get_ctor", nullptr);
        auto thr = (int (SV *)()) __loader_dlsym(h, "thread_test", nullptr);
        auto mth = (int (SV *)()) __loader_dlsym(h, "math_test", nullptr);
        CHECK(entry && ctor && thr && mth);
        if (ctor) {
            STEP("call_get_ctor");
            CHECK(ctor() == 7);
        }
        if (entry) {
            STEP("call_entry");
            int r = entry();
            printf("TESTSTEP entry=%d\n", r);
            CHECK(r == 0);
        }
        if (mth) {
            STEP("call_math");
            int r = mth();
            printf("TESTSTEP math=%d\n", r);
            CHECK(r == 0);
        }
        if (thr) {
            STEP("call_thread");
            int r = thr();
            printf("TESTSTEP thread=%d\n", r);
            CHECK(r == 0);
        }
        STEP("eh_frame");
        CHECK(write_file("ehtest.so", ehtest_so, sizeof(ehtest_so)));
        void *eh = __loader_dlopen("./ehtest.so", 2, nullptr);
        if (!eh) {
            const char *err = __loader_dlerror();
            printf("TESTFAIL dlopen ehtest: %s\n", err ? err : "(null)");
            fails++;
        } else {
            auto et = (int (SV *)()) __loader_dlsym(eh, "eh_test", nullptr);
            CHECK(et != nullptr);
            if (et) {
                int r = et();
                printf("TESTSTEP eh_test=%d\n", r);
                CHECK(r == 0);
            }
            CHECK(__loader_dlclose(eh) == 0);
        }
        if (getenv("SHIM_NDK_TEST")) {
            STEP("ndk");
            if (FILE *uf = fopen("ndk_und.txt", "r")) {
                char line[512];
                FILE *mf = fopen("ndk_missing.txt", "w");
                int total = 0;
                while (fgets(line, sizeof(line), uf)) {
                    line[strcspn(line, "\r\n")] = 0;
                    if (!*line || syms.count(line) || msyms.count(line) || !strncmp(line, "__loader_", 9) || !strncmp(line, "dl", 2))
                        continue;
                    total++;
                    if (mf)
                        fprintf(mf, "%s\n", line);
                }
                fclose(uf);
                if (mf)
                    fclose(mf);
                printf("TESTNDK nosym_total=%d\n", total);
            } else {
                printf("TESTNDK no ndk_und.txt\n");
            }
            STEP("dlopen_cxx");
            void *cxx = __loader_dlopen("./libc++_shared.so", 2, nullptr);
            if (!cxx) {
                const char *err = __loader_dlerror();
                printf("TESTFAIL dlopen libc++_shared: %s\n", err ? err : "(null)");
                fails++;
            } else {
                printf("TESTNDK libc++_shared loaded\n");
                STEP("dlopen_ndktest");
                void *nt = __loader_dlopen("./ndktest.so", 2, nullptr);
                if (!nt) {
                    const char *err = __loader_dlerror();
                    printf("TESTFAIL dlopen ndktest: %s\n", err ? err : "(null)");
                    fails++;
                } else {
                    printf("TESTNDK ndktest loaded\n");
                    const char *names[] = {"ndk_static", "ndk_strings", "ndk_smart", "ndk_numeric", "ndk_time", "ndk_eh", "ndk_thread", "ndk_stream"};
                    for (const char *n : names) {
                        auto fn = (int (SV *)()) __loader_dlsym(nt, n, nullptr);
                        if (!fn) {
                            printf("TESTFAIL dlsym %s\n", n);
                            fails++;
                            continue;
                        }
                        STEP(n);
                        int r = fn();
                        printf("TESTNDK %s=%d\n", n, r);
                        CHECK(r == 0);
                    }
                    CHECK(__loader_dlclose(nt) == 0);
                }
            }
        }
        STEP("dlclose");
        CHECK(__loader_dlclose(h) == 0);
    } catch (const std::exception &e) {
        printf("TESTFAIL exception: %s\n", e.what());
        fails++;
    }
    if (fails)
        printf("TESTFAIL total %d\n", fails);
    else
        printf("TESTOK linker\n");
    return fails != 0;
}
