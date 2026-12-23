#include <cstdint>
#include <cstdio>
#include <atomic>

namespace {
struct Entry { void *target; const char *name; };
std::atomic<int> g_depth{0};
std::atomic<int> g_lines{0};
}

extern "C" __attribute__((sysv_abi, used)) void *pairip_trace_log(Entry *e, void *caller, uint64_t a1, uint64_t a2) {
    if (g_depth.load() > 0 && g_lines.fetch_add(1) < 3000) {
        fprintf(stderr, "Trace/PairIP import %s(0x%llx, 0x%llx) caller=%p\n", e->name,
                (unsigned long long) a1, (unsigned long long) a2, caller);
        fflush(stderr);
    }
    return e->target;
}

extern "C" void pairip_trace_trampoline();

asm(
    ".text\n"
    ".globl pairip_trace_trampoline\n"
    "pairip_trace_trampoline:\n"
    "pushq %rbp\n"
    "movq %rsp, %rbp\n"
    "pushq %rax\n pushq %rdi\n pushq %rsi\n pushq %rdx\n pushq %rcx\n pushq %r8\n pushq %r9\n pushq %r10\n"
    "subq $128, %rsp\n"
    "movdqu %xmm0, 0(%rsp)\n movdqu %xmm1, 16(%rsp)\n movdqu %xmm2, 32(%rsp)\n movdqu %xmm3, 48(%rsp)\n"
    "movdqu %xmm4, 64(%rsp)\n movdqu %xmm5, 80(%rsp)\n movdqu %xmm6, 96(%rsp)\n movdqu %xmm7, 112(%rsp)\n"
    "movq %rsi, %rcx\n"
    "movq %rdi, %rdx\n"
    "movq 8(%rbp), %rsi\n"
    "movq %r11, %rdi\n"
    "call pairip_trace_log\n"
    "movq %rax, %r11\n"
    "movdqu 0(%rsp), %xmm0\n movdqu 16(%rsp), %xmm1\n movdqu 32(%rsp), %xmm2\n movdqu 48(%rsp), %xmm3\n"
    "movdqu 64(%rsp), %xmm4\n movdqu 80(%rsp), %xmm5\n movdqu 96(%rsp), %xmm6\n movdqu 112(%rsp), %xmm7\n"
    "addq $128, %rsp\n"
    "popq %r10\n popq %r9\n popq %r8\n popq %rcx\n popq %rdx\n popq %rsi\n popq %rdi\n popq %rax\n"
    "popq %rbp\n"
    "jmpq *%r11\n"
);

void pairip_trace_write_stub(uint8_t *code, void *target, const char *name) {
    auto *e = new Entry{target, name};
    void *t = reinterpret_cast<void *>(&pairip_trace_trampoline);
    code[0] = 0x49; code[1] = 0xbb;
    __builtin_memcpy(code + 2, &e, 8);
    code[10] = 0xff; code[11] = 0x25;
    __builtin_memset(code + 12, 0, 4);
    __builtin_memcpy(code + 16, &t, 8);
}

void pairip_trace_enter() { g_depth.fetch_add(1); }
void pairip_trace_leave() { g_depth.fetch_sub(1); }
