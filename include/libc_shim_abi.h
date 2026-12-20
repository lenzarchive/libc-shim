#pragma once

#include <cstdint>
#include <cstring>
#include <new>
#include <tuple>
#include <type_traits>
#include <utility>

#if defined(_WIN32)
#define SHIM_MS_ABI
#else
#define SHIM_MS_ABI __attribute__((ms_abi))
#endif
#define SHIM_SYSV_ABI __attribute__((sysv_abi))

namespace shim {
namespace abi {

struct sysv_regs { uint64_t gp[6]; uint64_t fp[8]; const uint64_t *stack; uint64_t ret_gp; uint64_t ret_fp; uint64_t ret_gp2; uint64_t ret_fp2; };
struct ms_regs { uint64_t gp[4]; uint64_t fp[4]; const uint64_t *stack; uint64_t ret_gp; uint64_t ret_fp; };

struct sysv_va { uint32_t gp_offset; uint32_t fp_offset; void *overflow; void *reg_save; };

struct stub_ctx {
    void (SHIM_MS_ABI *dispatch)(stub_ctx *, void *);
    void *target;
};

extern "C" void shim_sysv_setjmp();
extern "C" void shim_sysv_longjmp();

void *make_stub(bool reverse, stub_ctx *ctx);
void *get_reverse_stub(void *dispatch, void *target);

template <typename T> constexpr bool supported_v =
    std::is_integral_v<T> || std::is_enum_v<T> || std::is_pointer_v<T> ||
    (std::is_floating_point_v<T> && sizeof(T) <= 8);

template <typename T> inline constexpr bool int_struct_v = false;
template <typename T> inline constexpr bool sse_struct_v = false;
template <typename T> inline constexpr int sysv_sse_mask_v = -1;

template <typename T> constexpr int agg_eightbytes() { return static_cast<int>((sizeof(T) + 7) / 8); }

constexpr int sse_count(int m) {
    int k = 0;
    for (; m; m >>= 1)
        k += m & 1;
    return k;
}

template <typename T> constexpr int agg_sse_mask() {
    if constexpr (int_struct_v<T>)
        return 0;
    else if constexpr (sse_struct_v<T>)
        return (1 << agg_eightbytes<T>()) - 1;
    else
        return sysv_sse_mask_v<T>;
}

template <typename T, bool = std::is_class_v<T> && std::is_trivially_copyable_v<T>> struct agg_impl : std::false_type {};
template <typename T> struct agg_impl<T, true> : std::bool_constant<(alignof(T) <= 8)> {};
template <typename T> inline constexpr bool is_agg_v = agg_impl<T>::value;

template <typename T> inline constexpr bool ms_small_agg_v = is_agg_v<T> && (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8);
template <typename T> inline constexpr bool ms_hidden_ret_v = is_agg_v<T> && !ms_small_agg_v<T>;
template <typename T> inline constexpr bool sysv_hidden_ret_v = is_agg_v<T> && sizeof(T) > 16;
template <typename T> inline constexpr bool sysv_reg_agg_v = is_agg_v<T> && sizeof(T) <= 16 && agg_sse_mask<T>() >= 0;
template <typename T> inline constexpr bool agg_param_fwd_v = (is_agg_v<T> && sizeof(T) > 16) || sysv_reg_agg_v<T>;
template <typename T> inline constexpr bool agg_ret_fwd_v = sysv_hidden_ret_v<T> || sysv_reg_agg_v<T>;

template <typename T> T from_raw(uint64_t raw) {
    if constexpr (std::is_pointer_v<T>) return reinterpret_cast<T>(static_cast<uintptr_t>(raw));
    else if constexpr (std::is_same_v<T, bool>) return (raw & 0xff) != 0;
    else if constexpr (std::is_enum_v<T>) return static_cast<T>(static_cast<std::underlying_type_t<T>>(raw));
    else return static_cast<T>(raw);
}

template <typename T> T float_from_raw(uint64_t raw) {
    T v;
    std::memcpy(&v, &raw, sizeof(T));
    return v;
}

template <typename R> void store_sysv_agg(sysv_regs *r, const R &v) {
    constexpr int n = agg_eightbytes<R>();
    constexpr int m = agg_sse_mask<R>();
    static_assert(n <= 2 && m >= 0);
    uint64_t buf[2] = {};
    std::memcpy(buf, &v, sizeof(R));
    uint64_t *g[2] = {&r->ret_gp, &r->ret_gp2};
    uint64_t *f[2] = {&r->ret_fp, &r->ret_fp2};
    int gi = 0, fi = 0;
    for (int i = 0; i < n; i++)
        *(((m >> i) & 1) ? f[fi++] : g[gi++]) = buf[i];
}

template <typename R, typename Regs> void store_ret(Regs *r, R v) {
    if constexpr (std::is_void_v<R>) {
    } else if constexpr (std::is_class_v<R>) {
        if constexpr (std::is_same_v<Regs, sysv_regs>) {
            store_sysv_agg<R>(r, v);
        } else {
            r->ret_gp = 0;
            std::memcpy(&r->ret_gp, &v, sizeof(R));
        }
    } else if constexpr (std::is_floating_point_v<R>) {
        r->ret_fp = 0;
        std::memcpy(&r->ret_fp, &v, sizeof(R));
    } else if constexpr (std::is_pointer_v<R>) {
        r->ret_gp = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(v));
    } else if constexpr (std::is_signed_v<R>) {
        r->ret_gp = static_cast<uint64_t>(static_cast<int64_t>(v));
    } else {
        r->ret_gp = static_cast<uint64_t>(v);
    }
}

struct ms_cursor { ms_regs *r; int pos = 0; };

template <typename T> T ms_agg_next(ms_cursor &c) {
    int p = c.pos++;
    uint64_t raw = p < 4 ? c.r->gp[p] : c.r->stack[p - 4];
    alignas(T) unsigned char b[sizeof(T)];
    if constexpr (ms_small_agg_v<T>)
        std::memcpy(b, &raw, sizeof(T));
    else
        std::memcpy(b, reinterpret_cast<const void *>(static_cast<uintptr_t>(raw)), sizeof(T));
    return *reinterpret_cast<T *>(b);
}

template <typename T> T ms_next(ms_cursor &c) {
    if constexpr (is_agg_v<T>) {
        return ms_agg_next<T>(c);
    } else {
        int p = c.pos++;
        if constexpr (std::is_floating_point_v<T>)
            return float_from_raw<T>(p < 4 ? c.r->fp[p] : c.r->stack[p - 4]);
        else
            return from_raw<T>(p < 4 ? c.r->gp[p] : c.r->stack[p - 4]);
    }
}

template <typename R, typename... A, size_t... I>
R call_sysv(void *target, std::tuple<A...> &t, std::index_sequence<I...>) {
    auto fn = reinterpret_cast<R (SHIM_SYSV_ABI *)(A...)>(target);
    return fn(std::get<I>(t)...);
}

template <typename R, typename... A>
void SHIM_MS_ABI rev_dispatch(stub_ctx *c, void *rp) {
    auto *r = static_cast<ms_regs *>(rp);
    [[maybe_unused]] ms_cursor cur{r, ms_hidden_ret_v<R> ? 1 : 0};
    std::tuple<A...> t{ms_next<A>(cur)...};
    if constexpr (std::is_void_v<R>)
        call_sysv<R, A...>(c->target, t, std::index_sequence_for<A...>{});
    else if constexpr (ms_hidden_ret_v<R>) {
        auto *out = reinterpret_cast<R *>(static_cast<uintptr_t>(r->gp[0]));
        new (out) R(call_sysv<R, A...>(c->target, t, std::index_sequence_for<A...>{}));
        r->ret_gp = r->gp[0];
    } else
        store_ret<R>(r, call_sysv<R, A...>(c->target, t, std::index_sequence_for<A...>{}));
}

template <typename T> struct fn_ptr_info : std::false_type {};
template <typename R, typename... A> struct fn_ptr_info<R (SHIM_MS_ABI *)(A...)> : std::true_type {
    static void *wrap(uint64_t raw) {
        if (raw < 0x10000 || raw == ~0ull)
            return reinterpret_cast<void *>(static_cast<uintptr_t>(raw));
        return get_reverse_stub(reinterpret_cast<void *>(&rev_dispatch<R, A...>), reinterpret_cast<void *>(static_cast<uintptr_t>(raw)));
    }
};

struct sysv_cursor { sysv_regs *r; int gp = 0, fp = 0, st = 0; };

template <typename T> T sysv_agg_next(sysv_cursor &c) {
    constexpr size_t n = (sizeof(T) + 7) / 8;
    uint64_t buf[n] = {};
    bool in_regs = false;
    if constexpr (sizeof(T) <= 16) {
        constexpr int m = agg_sse_mask<T>();
        static_assert(m >= 0);
        constexpr int nf = sse_count(m);
        constexpr int ng = static_cast<int>(n) - nf;
        if (c.gp + ng <= 6 && c.fp + nf <= 8) {
            for (size_t i = 0; i < n; i++)
                buf[i] = ((m >> i) & 1) ? c.r->fp[c.fp++] : c.r->gp[c.gp++];
            in_regs = true;
        }
    }
    if (!in_regs) {
        for (size_t i = 0; i < n; i++)
            buf[i] = c.r->stack[c.st++];
    }
    alignas(T) unsigned char b[sizeof(T)];
    std::memcpy(b, buf, sizeof(T));
    return *reinterpret_cast<T *>(b);
}

template <typename T> T sysv_next(sysv_cursor &c) {
    if constexpr (is_agg_v<T>) {
        return sysv_agg_next<T>(c);
    } else if constexpr (std::is_floating_point_v<T>) {
        return float_from_raw<T>(c.fp < 8 ? c.r->fp[c.fp++] : c.r->stack[c.st++]);
    } else {
        uint64_t raw = c.gp < 6 ? c.r->gp[c.gp++] : c.r->stack[c.st++];
        if constexpr (fn_ptr_info<T>::value)
            return reinterpret_cast<T>(fn_ptr_info<T>::wrap(raw));
        else
            return from_raw<T>(raw);
    }
}

template <typename R, typename... A, size_t... I>
R call_host(void *target, std::tuple<A...> &t, std::index_sequence<I...>) {
    auto fn = reinterpret_cast<R (SHIM_MS_ABI *)(A...)>(target);
    return fn(std::get<I>(t)...);
}

template <typename R, typename... A>
void SHIM_MS_ABI fwd_dispatch(stub_ctx *c, void *rp) {
    auto *r = static_cast<sysv_regs *>(rp);
    [[maybe_unused]] sysv_cursor cur{r, sysv_hidden_ret_v<R> ? 1 : 0};
    std::tuple<A...> t{sysv_next<A>(cur)...};
    if constexpr (std::is_void_v<R>)
        call_host<R, A...>(c->target, t, std::index_sequence_for<A...>{});
    else if constexpr (sysv_hidden_ret_v<R>) {
        auto *out = reinterpret_cast<R *>(static_cast<uintptr_t>(r->gp[0]));
        new (out) R(call_host<R, A...>(c->target, t, std::index_sequence_for<A...>{}));
        r->ret_gp = r->gp[0];
    } else
        store_ret<R>(r, call_host<R, A...>(c->target, t, std::index_sequence_for<A...>{}));
}

constexpr int va_extra = 6;

template <typename R, typename... A, size_t... I, size_t... E>
R call_host_va(void *target, std::tuple<A...> &t, uint64_t *e, std::index_sequence<I...>, std::index_sequence<E...>) {
    auto fn = reinterpret_cast<R (SHIM_MS_ABI *)(A..., ...)>(target);
    return fn(std::get<I>(t)..., e[E]...);
}

template <typename R, typename... A>
void SHIM_MS_ABI fwd_dispatch_va(stub_ctx *c, void *rp) {
    auto *r = static_cast<sysv_regs *>(rp);
    [[maybe_unused]] sysv_cursor cur{r};
    std::tuple<A...> t{sysv_next<A>(cur)...};
    uint64_t e[va_extra];
    for (int i = 0; i < va_extra; i++)
        e[i] = cur.gp < 6 ? r->gp[cur.gp++] : r->stack[cur.st++];
    if constexpr (std::is_void_v<R>)
        call_host_va<R, A...>(c->target, t, e, std::index_sequence_for<A...>{}, std::make_index_sequence<va_extra>{});
    else
        store_ret<R>(r, call_host_va<R, A...>(c->target, t, e, std::index_sequence_for<A...>{}, std::make_index_sequence<va_extra>{}));
}

template <typename R> constexpr bool ret_supported() {
    if constexpr (std::is_void_v<R>) return true;
    else return supported_v<R> || agg_ret_fwd_v<R>;
}

template <typename R> constexpr bool ret_supported_scalar() {
    if constexpr (std::is_void_v<R>) return true;
    else return supported_v<R>;
}

template <typename R, typename... A> constexpr bool all_supported_v = ret_supported<R>() && ((supported_v<A> || agg_param_fwd_v<A>) && ...);
template <typename R, typename... A> constexpr bool all_supported_scalar_v = ret_supported_scalar<R>() && (supported_v<A> && ...);

template <typename R, typename... A> void *wrap_fwd(R (SHIM_MS_ABI *fn)(A...)) {
    if constexpr (!all_supported_v<R, A...>) {
        return reinterpret_cast<void *>(fn);
    } else {
        auto *ctx = new stub_ctx{&fwd_dispatch<R, A...>, reinterpret_cast<void *>(fn)};
        return make_stub(false, ctx);
    }
}

template <typename R, typename... A> void *wrap_fwd(R (SHIM_MS_ABI *fn)(A..., ...)) {
    if constexpr (!all_supported_scalar_v<R, A...>) {
        return reinterpret_cast<void *>(fn);
    } else {
        auto *ctx = new stub_ctx{&fwd_dispatch_va<R, A...>, reinterpret_cast<void *>(fn)};
        return make_stub(false, ctx);
    }
}

template <typename... A, size_t... I>
void va_fill(std::tuple<A...> &t, sysv_cursor &cur, std::index_sequence<I...>) {
    ((std::get<I>(t) = sysv_next<std::tuple_element_t<I, std::tuple<A...>>>(cur)), ...);
}

template <typename R, typename... A>
void SHIM_MS_ABI fwd_dispatch_vt(stub_ctx *c, void *rp) {
    constexpr size_t N = sizeof...(A);
    static_assert(N >= 1, "va function needs a trailing sysv_va pointer");
    static_assert(std::is_same_v<std::tuple_element_t<N - 1, std::tuple<A...>>, sysv_va *>, "last parameter must be sysv_va*");
    auto *r = static_cast<sysv_regs *>(rp);
    sysv_cursor cur{r};
    std::tuple<A...> t{};
    va_fill(t, cur, std::make_index_sequence<N - 1>{});
    alignas(16) unsigned char save[176] = {};
    for (int i = 0; i < 6; i++)
        std::memcpy(save + 8 * i, &r->gp[i], 8);
    for (int i = 0; i < 8; i++)
        std::memcpy(save + 48 + 16 * i, &r->fp[i], 8);
    sysv_va tag{static_cast<uint32_t>(cur.gp * 8), static_cast<uint32_t>(48 + cur.fp * 16),
                const_cast<uint64_t *>(r->stack + cur.st), save};
    std::get<N - 1>(t) = &tag;
    if constexpr (std::is_void_v<R>)
        call_host<R, A...>(c->target, t, std::index_sequence_for<A...>{});
    else
        store_ret<R>(r, call_host<R, A...>(c->target, t, std::index_sequence_for<A...>{}));
}

template <typename R, typename... A> void *va_wrap(R (SHIM_MS_ABI *fn)(A...)) {
    auto *ctx = new stub_ctx{&fwd_dispatch_vt<R, A...>, reinterpret_cast<void *>(fn)};
    return make_stub(false, ctx);
}

}
}
