#include <cstdio>
#include <cstdlib>

extern "C" void __assert(const char *file, int line, const char *msg) {
    fprintf(stderr, "assert failed at %s:%d: %s\n", file, line, msg);
    fflush(stderr);
    abort();
}

asm(R"(
.data
.globl __rela_iplt_start
.globl __rela_iplt_end
.p2align 3
__rela_iplt_start:
__rela_iplt_end:
.quad 0
)");
