#include <libc_shim_abi.h>
#include <map>
#include <mutex>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif

asm(R"(
.text
.globl shim_abi_entry
shim_abi_entry:
    pushq %rbp
    movq %rsp, %rbp
    subq $192, %rsp
    leaq 32(%rsp), %rax
    movq %rdi, 0(%rax)
    movq %rsi, 8(%rax)
    movq %rdx, 16(%rax)
    movq %rcx, 24(%rax)
    movq %r8, 32(%rax)
    movq %r9, 40(%rax)
    movq %xmm0, 48(%rax)
    movq %xmm1, 56(%rax)
    movq %xmm2, 64(%rax)
    movq %xmm3, 72(%rax)
    movq %xmm4, 80(%rax)
    movq %xmm5, 88(%rax)
    movq %xmm6, 96(%rax)
    movq %xmm7, 104(%rax)
    leaq 16(%rbp), %rdx
    movq %rdx, 112(%rax)
    movq $0, 120(%rax)
    movq $0, 128(%rax)
    movq $0, 136(%rax)
    movq $0, 144(%rax)
    movq %rax, %rdx
    movq %r11, %rcx
    callq *(%r11)
    movq 152(%rsp), %rax
    movq 168(%rsp), %rdx
    movq 160(%rsp), %xmm0
    movq 176(%rsp), %xmm1
    leave
    ret
.globl shim_abi_rentry
shim_abi_rentry:
    pushq %rbp
    movq %rsp, %rbp
    subq $176, %rsp
    leaq 32(%rsp), %rax
    movq %rcx, 0(%rax)
    movq %rdx, 8(%rax)
    movq %r8, 16(%rax)
    movq %r9, 24(%rax)
    movq %xmm0, 32(%rax)
    movq %xmm1, 40(%rax)
    movq %xmm2, 48(%rax)
    movq %xmm3, 56(%rax)
    leaq 48(%rbp), %rdx
    movq %rdx, 64(%rax)
    movq $0, 72(%rax)
    movq $0, 80(%rax)
    movq %rax, %rdx
    movq %r11, %rcx
    callq *(%r11)
    movq 104(%rsp), %rax
    movq 112(%rsp), %xmm0
    leave
    ret
.globl shim_sysv_setjmp
shim_sysv_setjmp:
    movq %rbx, 0(%rdi)
    movq %rbp, 8(%rdi)
    movq %r12, 16(%rdi)
    movq %r13, 24(%rdi)
    movq %r14, 32(%rdi)
    movq %r15, 40(%rdi)
    leaq 8(%rsp), %rdx
    movq %rdx, 48(%rdi)
    movq (%rsp), %rdx
    movq %rdx, 56(%rdi)
    xorl %eax, %eax
    ret
.globl shim_sysv_longjmp
shim_sysv_longjmp:
    movl %esi, %eax
    testl %eax, %eax
    jnz 1f
    movl $1, %eax
1:
    movq 0(%rdi), %rbx
    movq 8(%rdi), %rbp
    movq 16(%rdi), %r12
    movq 24(%rdi), %r13
    movq 32(%rdi), %r14
    movq 40(%rdi), %r15
    movq 48(%rdi), %rsp
    jmpq *56(%rdi)
)");

extern "C" void shim_abi_entry();
extern "C" void shim_abi_rentry();
extern "C" void shim_sysv_setjmp();
extern "C" void shim_sysv_longjmp();

namespace shim {
namespace abi {

static std::mutex stub_mutex;

static unsigned char *alloc_stub() {
    static unsigned char *page = nullptr;
    static size_t used = 0;
    constexpr size_t cap = 65536, size = 32;
    if (!page || used + size > cap) {
#ifdef _WIN32
        page = (unsigned char *) VirtualAlloc(nullptr, cap, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
#else
        void *p = mmap(nullptr, cap, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        page = p == MAP_FAILED ? nullptr : (unsigned char *) p;
#endif
        used = 0;
        if (!page)
            return nullptr;
    }
    unsigned char *r = page + used;
    used += size;
    return r;
}

void *make_stub(bool reverse, stub_ctx *ctx) {
    std::lock_guard<std::mutex> lock(stub_mutex);
    unsigned char *s = alloc_stub();
    if (!s)
        return nullptr;
    uint64_t c = (uint64_t) (uintptr_t) ctx;
    uint64_t e = reverse ? (uint64_t) (uintptr_t) &shim_abi_rentry : (uint64_t) (uintptr_t) &shim_abi_entry;
    s[0] = 0x49; s[1] = 0xBB;
    std::memcpy(s + 2, &c, 8);
    s[10] = 0x48; s[11] = 0xB8;
    std::memcpy(s + 12, &e, 8);
    s[20] = 0xFF; s[21] = 0xE0;
    return s;
}

void *get_reverse_stub(void *dispatch, void *target) {
    static std::map<std::pair<void *, void *>, void *> cache;
    {
        std::lock_guard<std::mutex> lock(stub_mutex);
        auto it = cache.find({dispatch, target});
        if (it != cache.end())
            return it->second;
    }
    auto *ctx = new stub_ctx{(void (SHIM_MS_ABI *)(stub_ctx *, void *)) dispatch, target};
    void *s = make_stub(true, ctx);
    std::lock_guard<std::mutex> lock(stub_mutex);
    cache[{dispatch, target}] = s;
    return s;
}

}
}
