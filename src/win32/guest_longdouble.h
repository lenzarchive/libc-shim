#pragma once
#include <cstdint>
#include <cstring>

#define GUEST_ABI __attribute__((sysv_abi))

struct guest_lldiv_t {
    long long quot;
    long long rem;
};

static GUEST_ABI __float128 guest_frexpl(__float128 x, int *e) {
    uint64_t bits[2];
    std::memcpy(bits, &x, sizeof(x));
    int exponent = (int) ((bits[1] >> 48) & 0x7fff);
    if (exponent == 0x7fff) {
        *e = 0;
        return x;
    }
    int adjust = 0;
    if (exponent == 0) {
        if ((bits[1] << 1) == 0 && bits[0] == 0) {
            *e = 0;
            return x;
        }
        uint64_t scale[2] = {0, (uint64_t) (16383 + 120) << 48};
        __float128 factor;
        std::memcpy(&factor, scale, sizeof(factor));
        x *= factor;
        std::memcpy(bits, &x, sizeof(x));
        exponent = (int) ((bits[1] >> 48) & 0x7fff);
        adjust = -120;
    }
    *e = exponent - 16382 + adjust;
    bits[1] = (bits[1] & 0x8000ffffffffffffULL) | (0x3ffeULL << 48);
    std::memcpy(&x, bits, sizeof(x));
    return x;
}

static GUEST_ABI __float128 guest_pow2q(int n) {
    uint64_t bits[2] = {0, (uint64_t) (16383 + n) << 48};
    __float128 r;
    std::memcpy(&r, bits, sizeof(r));
    return r;
}

static GUEST_ABI __float128 guest_ldexpl(__float128 x, int n) {
    if (n > 16383) {
        x *= guest_pow2q(16383);
        n -= 16383;
        if (n > 16383) {
            x *= guest_pow2q(16383);
            n -= 16383;
            if (n > 16383)
                n = 16383;
        }
    } else if (n < -16382) {
        x *= guest_pow2q(-16382 + 113);
        n += 16382 - 113;
        if (n < -16382) {
            x *= guest_pow2q(-16382 + 113);
            n += 16382 - 113;
            if (n < -16382)
                n = -16382;
        }
    }
    return x * guest_pow2q(n);
}

static GUEST_ABI guest_lldiv_t guest_lldiv(long long a, long long b) {
    return {a / b, a % b};
}
