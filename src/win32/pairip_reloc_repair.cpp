#include <libc_shim.h>
#include "../common.h"
#include <windows.h>
#include <string>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <log.h>

// ---------------------------------------------------------------------------
// PairIP relocation repair for libraries whose .rela.plt entries were stripped
// (seen on libPlayFabMultiplayer.so in MCPE 1.26.45.1 x86_64).
//
// The obfuscator removed relocations + dynsym entries for a subset of libc
// imports. The PLT stubs and GOT slots remain; with BIND_NOW nothing fills
// such slots at load time, so each still holds the raw link-time value
// (the PLT push-fragment address) and the first call through it jumps without
// the load bias -> SIGSEGV.
//
// Repair runs from the linker's relocated-notification callback (registered
// by mcpelauncher-core), i.e. after relocation and BEFORE constructors:
//   1. Parse PT_DYNAMIC -> DT_PLTGOT / DT_JMPREL / DT_PLTRELSZ / DT_SYMTAB /
//      DT_STRTAB / DT_SYMENT / DT_STRTSZ.
//   2. Collect rows covered by surviving .rela.plt entries (by slot vaddr).
//   3. For every row slot that still holds a raw link-time PLT address
//      (0x444000..0x446000 window of this build): resolve the import by
//      looking the name up in libc.so (via the host-registered resolver) when
//      the name is known, or neutralize the slot with a logging stub when the
//      name was not recoverable.
// Row -> name data was recovered from the orphaned dynstr strings and the
// stubs' `push $index` lazy-binding fragments of the affected build.
// ---------------------------------------------------------------------------

namespace {

struct Elf64_Ehdr {
    unsigned char e_ident[16];
    uint16_t e_type, e_machine;
    uint32_t e_version;
    uint64_t e_entry, e_phoff, e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
};

struct Elf64_Phdr {
    uint32_t p_type, p_flags;
    uint64_t p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
};

struct Elf64_Dyn {
    int64_t d_tag;
    union {
        uint64_t d_val;
        uint64_t d_ptr;
    } d_un;
};

struct Elf64_Rela {
    uint64_t r_offset, r_info;
    int64_t r_addend;
};

struct Elf64_Sym {
    uint32_t st_name;
    unsigned char st_info, st_other;
    uint16_t st_shndx;
    uint64_t st_value, st_size;
};

constexpr char ELFMAG[] = "\177ELF";
constexpr size_t SELFMAG = 4;
constexpr uint32_t PT_LOAD = 1, PT_DYNAMIC = 2;
constexpr int64_t DT_NULL = 0, DT_PLTRELSZ = 2, DT_PLTGOT = 3, DT_STRTAB = 5, DT_SYMTAB = 6,
                  DT_STRSZ = 10, DT_SYMENT = 11, DT_JMPREL = 23;


struct PfpRowName {
    uint16_t index;
    const char *name;
};

constexpr PfpRowName kPlayFabRowNames[] = {
#include "playfab_reloc_rows.inc"
};

// logging / neutralizing stub, guest ABI (SysV) - host-native on this build
extern "C" __attribute__((sysv_abi)) long long
playfab_raw_slot_stub(long long a0, long long a1, long long a2,
                      long long a3, long long a4, long long a5) {
    (void) a0; (void) a1; (void) a2; (void) a3; (void) a4; (void) a5;
    static int calls = 0;
    if (calls++ < 50 || (calls % 100) == 0)
        Log::warn("Shim/PairIP", "unresolved slot called #%d from %llx (a0=%llx a1=%llx a2=%llx)",
                  calls, (unsigned long long) (uintptr_t) __builtin_return_address(0),
                  (unsigned long long) a0, (unsigned long long) a1, (unsigned long long) a2);
    return 0;
}

bool soname_base_is(const char *soname, const char *want) {
    const char *s = soname ? strrchr(soname, '/') : nullptr;
    const char *base = s ? s + 1 : soname;
    return base && strcmp(base, want) == 0;
}

bool soname_is_playfab(const char *soname) {
    return soname_base_is(soname, "libPlayFabMultiplayer.so");
}

bool soname_is_maesdk(const char *soname) {
    return soname_base_is(soname, "libmaesdk.so");
}

struct DynView {
    uintptr_t pltgot = 0;      // link-time vaddr
    const uint8_t *jmprel = nullptr; // mapped address of DT_JMPREL
    size_t pltrelsz = 0;
    const uint8_t *symtab = nullptr; // mapped address of DT_SYMTAB
    const char *strtab = nullptr;    // mapped address of DT_STRTAB
    size_t syment = 24;
    size_t strsz = 0;
    uintptr_t got_end = 0;
};

bool parse_dynamic(uintptr_t base, uintptr_t load_bias, size_t size, DynView &v) {
    auto *img = reinterpret_cast<const uint8_t *>(base);
    if (!img || size < sizeof(Elf64_Ehdr)) return false;
    auto *ehdr = reinterpret_cast<const Elf64_Ehdr *>(img);
    if (memcmp(ehdr->e_ident, ELFMAG, SELFMAG) != 0) return false;
    auto *phdr = reinterpret_cast<const Elf64_Phdr *>(img + ehdr->e_phoff);
    for (unsigned i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type != PT_DYNAMIC) continue;
        auto *dyn = reinterpret_cast<const Elf64_Dyn *>(load_bias + phdr[i].p_vaddr);
        size_t n = phdr[i].p_filesz / sizeof(Elf64_Dyn);
        for (size_t j = 0; j < n; j++) {
            if (dyn[j].d_tag == DT_NULL) break;
            switch (dyn[j].d_tag) {
                case DT_PLTGOT: v.pltgot = dyn[j].d_un.d_ptr; break;
                case DT_JMPREL: v.jmprel = reinterpret_cast<const uint8_t *>(load_bias + dyn[j].d_un.d_ptr); break;
                case DT_PLTRELSZ: v.pltrelsz = (size_t) dyn[j].d_un.d_val; break;
                case DT_SYMTAB: v.symtab = reinterpret_cast<const uint8_t *>(load_bias + dyn[j].d_un.d_ptr); break;
                case DT_SYMENT: v.syment = (size_t) dyn[j].d_un.d_val; break;
                case DT_STRTAB: v.strtab = reinterpret_cast<const char *>(load_bias + dyn[j].d_un.d_ptr); break;
                case DT_STRSZ: v.strsz = (size_t) dyn[j].d_un.d_val; break;
                default: break;
            }
        }
        break;
    }
    for (unsigned i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == PT_LOAD && v.pltgot >= phdr[i].p_vaddr && v.pltgot < phdr[i].p_vaddr + phdr[i].p_memsz)
            v.got_end = load_bias + phdr[i].p_vaddr + phdr[i].p_memsz;
    }
    return v.got_end != 0 && v.pltgot != 0 && v.jmprel != nullptr && v.symtab != nullptr && v.strtab != nullptr;
}

void *resolve_via_libc(const char *name) {
    auto fn = shim::get_playfab_symbol_resolver();
    if (!fn) return nullptr;
    return fn(name);
}

bool write_slot(uint64_t *slot, uint64_t value) {
    DWORD old_protect = 0;
    if (!VirtualProtect(slot, sizeof(uint64_t), PAGE_READWRITE, &old_protect)) {
        Log::warn("Shim/PairIP", "VirtualProtect failed for slot %p: %lu", (void *) slot, GetLastError());
        return false;
    }
    *slot = value;
    DWORD ignored = 0;
    VirtualProtect(slot, sizeof(uint64_t), old_protect, &ignored);
    return true;
}

} // namespace

void pairip_trace_write_stub(uint8_t *code, void *target, const char *name);
void pairip_trace_enter();
void pairip_trace_leave();

namespace {

using execute_program_fn = uint64_t (__attribute__((sysv_abi)) *)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
execute_program_fn g_execute_program = nullptr;

extern "C" __attribute__((sysv_abi)) uint64_t
pairip_execute_program_trace(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
    Log::info("Trace/PairIP", "ExecuteProgram enter %s 0x%llx", a1 ? reinterpret_cast<const char *>(a1) : "(null)",
              (unsigned long long) a2);
    pairip_trace_enter();
    uint64_t r = g_execute_program(a1, a2, a3, a4, a5, a6);
    pairip_trace_leave();
    Log::info("Trace/PairIP", "ExecuteProgram leave result=0x%llx", (unsigned long long) r);
    return r;
}

void trace_imports(const char *soname, uintptr_t base, uintptr_t load_bias, size_t size, bool all) {
    DynView v;
    if (!parse_dynamic(base, load_bias, size, v)) return;
    uint8_t *stubs = nullptr;
    size_t used = 0;
    constexpr size_t kStubSize = 32, kStubBytes = 64 * 1024;
    if (all) {
        stubs = static_cast<uint8_t *>(VirtualAlloc(nullptr, kStubBytes, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!stubs) return;
        Log::info("Trace/PairIP", "%s base=%p", soname, (void *) base);
    }
    auto *relas = reinterpret_cast<const Elf64_Rela *>(v.jmprel);
    for (size_t i = 0; i < v.pltrelsz / sizeof(Elf64_Rela); i++) {
        auto *sym = reinterpret_cast<const Elf64_Sym *>(v.symtab + (relas[i].r_info >> 32) * v.syment);
        if (sym->st_name == 0 || sym->st_name >= v.strsz) continue;
        const char *name = v.strtab + sym->st_name;
        auto *slot = reinterpret_cast<uint64_t *>(load_bias + relas[i].r_offset);
        if (*slot == 0) continue;
        if (all && sym->st_shndx == 0 && used + kStubSize <= kStubBytes) {
            pairip_trace_write_stub(stubs + used, reinterpret_cast<void *>(*slot), name);
            write_slot(slot, reinterpret_cast<uint64_t>(stubs + used));
            used += kStubSize;
        } else if (!all && strcmp(name, "ExecuteProgram") == 0) {
            g_execute_program = reinterpret_cast<execute_program_fn>(*slot);
            write_slot(slot, reinterpret_cast<uint64_t>(&pairip_execute_program_trace));
        }
    }
}

} // namespace

int pairip_patch_raw_wrapper(uintptr_t base, uintptr_t load_bias, size_t size);

namespace shim {

static playfab_symbol_resolver g_playfab_resolver = nullptr;

void set_playfab_symbol_resolver(playfab_symbol_resolver resolver) {
    g_playfab_resolver = resolver;
}

playfab_symbol_resolver get_playfab_symbol_resolver() {
    return g_playfab_resolver;
}

void repair_playfab_relocations(const char *soname, uintptr_t base, uintptr_t load_bias, size_t size) {
    DynView v;
    const bool use_playfab_names = soname_is_playfab(soname);
    if (!parse_dynamic(base, load_bias, size, v)) {
        Log::warn("Shim/PairIP", "relocation repair: failed to parse dynamic section");
        return;
    }
    Log::info("Shim/PairIP", "%s image base=%llx load_bias=%llx size=%llx got=%llx got_end=%llx pltrelsz=%llu",
              soname ? soname : "?", (unsigned long long) base, (unsigned long long) load_bias,
              (unsigned long long) size, (unsigned long long) v.pltgot,
              (unsigned long long) v.got_end, (unsigned long long) v.pltrelsz);

    // rows covered by surviving relocations (slot vaddr -> covered)
    size_t kept_count = v.pltrelsz / sizeof(Elf64_Rela);
    auto *relas = reinterpret_cast<const Elf64_Rela *>(v.jmprel);
    constexpr size_t kMaxRows = 8192;
    bool covered[kMaxRows] = {};
    int kept = 0;
    for (size_t i = 0; i < kept_count && i < kMaxRows; i++) {
        uint64_t off = relas[i].r_offset;
        if (off < v.pltgot) continue;
        size_t idx = (off - v.pltgot) / 8;
        if (idx < kMaxRows) {
            covered[idx] = true;
            kept++;
        }
    }

    auto *got = reinterpret_cast<uint64_t *>(load_bias + v.pltgot);
    void *stub_target = reinterpret_cast<void *>(&playfab_raw_slot_stub);

    int repaired = 0, neutralized = 0, already = 0, missing = 0;
    uintptr_t end = base + size;
    for (size_t idx = 3; idx < kMaxRows && reinterpret_cast<uintptr_t>(got + idx + 1) <= v.got_end; idx++) {
        uint64_t cur = got[idx];
        bool is_raw = cur != 0 && cur < size;
        if (covered[idx]) {
            // A relocation exists; if it failed to resolve the slot may still
            // be raw, but that is a linker-visible issue - leave it.
            continue;
        }
        if (!is_raw) {
            if (cur != 0) already++;
            continue;
        }
        uintptr_t entry = load_bias + cur - 6;
        if (entry < base || entry + 11 > end)
            continue;
        auto *stub = reinterpret_cast<const uint8_t *>(entry);
        int32_t rel = 0;
        uint32_t push = 0;
        memcpy(&rel, stub + 2, 4);
        memcpy(&push, stub + 7, 4);
        if (stub + 6 + rel != reinterpret_cast<const uint8_t *>(&got[idx]) || stub[6] != 0x68 ||
            (size_t) push + 3 != idx) {
            continue;
        }

        const char *name = nullptr;
        if (use_playfab_names) {
            for (const PfpRowName &rn : kPlayFabRowNames) {
                if (rn.index == push) {
                    name = rn.name;
                    break;
                }
            }
        }

        bool ok = false;
        if (name) {
            if (void *sym = resolve_via_libc(name)) {
                ok = write_slot(&got[idx], (uint64_t) (uintptr_t) sym);
                if (ok) repaired++;
                continue;
            }
            Log::warn("Shim/PairIP", "symbol %s not resolvable; neutralizing slot for row %zu",
                      name, idx);
        }
        if (write_slot(&got[idx], (uint64_t) (uintptr_t) stub_target)) {
            neutralized++;
            ok = true;
        }
        if (!ok) missing++;
    }

    if (repaired || neutralized || missing)
        Log::info("Shim/PairIP",
                  "%s relocation repair: repaired=%d neutralized=%d already=%d failed=%d",
                  soname ? soname : "?",
                  repaired, neutralized, already, missing);
}

int mcpelauncher_on_library_loaded(const char *soname, const char *realpath,
                                   uintptr_t base, uintptr_t load_bias, size_t size) {
    if (soname_is_playfab(soname) || soname_is_maesdk(soname)) {
        repair_playfab_relocations(soname, base, load_bias, size);
    }
    const bool trace = getenv("MCPELAUNCHER_TRACE_PAIRIP") != nullptr;
    if (trace && soname_is_maesdk(soname)) {
        trace_imports(soname, base, load_bias, size, false);
    }
    // existing pairipcore syscall-wrapper patch handling
    const char *names[2] = {soname, realpath};
    for (const char *n : names) {
        const char *s = n ? strrchr(n, '/') : nullptr;
        const char *b = s ? s + 1 : n;
        if (b && strcmp(b, "libpairipcore.so") == 0) {
            ::pairip_patch_raw_wrapper(base, load_bias, size);
            if (trace) {
                trace_imports(b, base, load_bias, size, true);
            }
            break;
        }
    }
    return 0;
}

} // namespace shim
