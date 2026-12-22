#pragma once

#include <vector>
#include <string>
#include <cstdint>
#ifdef _WIN32
#include "libc_shim_abi.h"
#endif

namespace shim {

    struct shimmed_symbol {
        const char *name;
        void *value;

        shimmed_symbol(const char *name, void *value)
            : name(name), value(value) {}

        template <typename Ret, typename ...Args>
        shimmed_symbol(const char *name, Ret (*ptr)(Args...))
#ifdef _WIN32
            : name(name), value(abi::wrap_fwd<Ret, Args...>(ptr)) {}
#else
            : name(name), value((void*) ptr) {}
#endif

        template <typename Ret, typename ...Args>
        shimmed_symbol(const char *name, Ret (*ptr)(Args..., ...))
#ifdef _WIN32
                : name(name), value(abi::wrap_fwd<Ret, Args...>(ptr)) {}
#else
                : name(name), value((void*) ptr) {}
#endif
    };

    std::vector<shimmed_symbol> get_shimmed_symbols();

    std::vector<shimmed_symbol> get_libm_shimmed_symbols();

#ifdef _WIN32
    // Called by the launcher after a guest library is relocated (before its
    // constructors). Repairs PairIP-stripped PLT relocations and patches the
    // libpairipcore raw syscall wrapper.
    int mcpelauncher_on_library_loaded(const char *soname, const char *realpath,
                                       uintptr_t base, uintptr_t load_bias, size_t size);

    // Resolver used by the relocation repair to bind stripped imports to
    // libc-shim implementations (registered by the launcher).
    using playfab_symbol_resolver = void *(*)(const char *name);
    void set_playfab_symbol_resolver(playfab_symbol_resolver resolver);
#endif

    // Rewrite filesystem access
    extern std::vector<std::pair<std::string, std::string>> rewrite_filesystem_access;

    [[noreturn]] void handle_runtime_error(const char* fmt, ...);
}