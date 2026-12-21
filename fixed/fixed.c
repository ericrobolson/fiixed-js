/* Q48.16 arithmetic adapted from Forge mvf-engine/runtime/sim/fixed.cpp.
 * Use unsigned magnitudes so INT64_MIN and overflow are well-defined. */
#include "fixed.h"
#include "constants.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SIGN (UINT64_C(1) << 63)
typedef struct {
    uint64_t hi, lo;
} Wide;
static Wide product(uint64_t x, uint64_t y)
{
#if defined(__SIZEOF_INT128__) && !defined(FX_PORTABLE)
    __uint128_t z = (__uint128_t)x * y;
    return (Wide){z >> 64, (uint64_t)z};
#else
    uint64_t a = x >> 32, b = (uint32_t)x, c = y >> 32, d = (uint32_t)y;
    uint64_t mid = (b * d >> 32) + (uint32_t)(a * d) + (uint32_t)(b * c);
    return (Wide){a * c + (a * d >> 32) + (b * c >> 32) + (mid >> 32),
                  (mid << 32) | (uint32_t)(b * d)};
#endif
}
// Quotient rounded once, ties to even. UINT64_MAX signals saturation.
static uint64_t quotient(Wide x, uint64_t y)
{
    if (x.hi >= y)
        return UINT64_MAX;
    uint64_t q, r;
#if defined(__SIZEOF_INT128__) && !defined(FX_PORTABLE)
    __uint128_t n = ((__uint128_t)x.hi << 64) | x.lo;
    q = n / y;
    r = n % y;
#else
    if (!x.hi) {
        q = x.lo / y;
        r = x.lo % y;
    } else {
        q = 0;
        r = x.hi;
        for (int i = 63; i >= 0; --i) {
            bool carry = r >> 63;
            r = (r << 1) | ((x.lo >> i) & 1);
            if (carry || r >= y) {
                r -= y;
                q |= UINT64_C(1) << i;
            }
        }
    }
#endif
    return q + (q != UINT64_MAX && (r > y - r || (r == y - r && (q & 1))));
}
static uint64_t scale(uint64_t x, uint64_t y, uint64_t d) { return quotient(product(x, y), d); }
static uint64_t mag(int64_t x) { return x < 0 ? 0 - (uint64_t)x : (uint64_t)x; }
static JSValue inf(bool neg) { return JS_MKVAL(neg ? JS_TAG_NEG_INF : JS_TAG_POS_INF, 0); }
static JSValue raw(int64_t x) { return JS_NewFixed(NULL, x); }
static JSValue number(uint64_t n, bool neg)
{
    if (n > SIGN - !neg)
        return inf(neg);
    if (!n && neg)
        return JS_MKVAL(JS_TAG_NEG_ZERO, 0);
    return raw((int64_t)(neg ? 0 - n : n));
}
JSValue JS_NewFixed(JSContext *ctx, int64_t n)
{
    (void)ctx;
    if (!(n & 65535) && n / UNIT == (int32_t)(n / UNIT))
        return JS_MKVAL(JS_TAG_INT, n / UNIT);
    JSValue v;
    v.tag = JS_TAG_FIXED;
    v.u.fixed = n;
    return v;
}
int JS_ToFixed(JSContext *ctx, int64_t *out, JSValueConst val)
{
    JSValue n = JS_ToNumber(ctx, val);
    if (JS_IsException(n))
        return -1;
    if (fx_inf(n) || JS_VALUE_IS_NAN(n)) {
        JS_ThrowRangeError(ctx, "non-finite fixed value");
        return -1;
    }
    *out = fx_raw(n);
    return 0;
}
int fx_compare(JSValue a, JSValue b)
{
    if (JS_VALUE_IS_NAN(a) || JS_VALUE_IS_NAN(b))
        return 2;
    if (fx_inf(a) || fx_inf(b))
        return a.tag == b.tag ? 0 : a.tag == JS_TAG_NEG_INF || b.tag == JS_TAG_POS_INF ? -1 : 1;
    int64_t x = fx_raw(a), y = fx_raw(b);
    return (x > y) - (x < y);
}
JSValue fx_neg(JSValue v)
{
    if (JS_VALUE_IS_NAN(v))
        return v;
    if (fx_inf(v))
        return inf(!fx_negative(v));
    return number(mag(fx_raw(v)), !fx_negative(v));
}
JSValue fx_add(JSValue a, JSValue b, bool sub)
{
    if (JS_VALUE_IS_NAN(a) || JS_VALUE_IS_NAN(b))
        return JS_NAN;
    bool na = fx_negative(a), nb = fx_negative(b) ^ sub;
    if (fx_inf(a))
        return fx_inf(b) && na != nb ? JS_NAN : a;
    if (fx_inf(b))
        return inf(nb);
    uint64_t x = mag(fx_raw(a)), y = mag(fx_raw(b));
    if (na == nb)
        return x + y < x ? inf(na) : number(x + y, na);
    return x == y ? raw(0) : x > y ? number(x - y, na) : number(y - x, nb);
}
static bool zero(JSValue v) { return !fx_inf(v) && !JS_VALUE_IS_NAN(v) && !fx_raw(v); }
JSValue fx_mul(JSValue a, JSValue b)
{
    bool neg = fx_negative(a) ^ fx_negative(b);
    if (JS_VALUE_IS_NAN(a) || JS_VALUE_IS_NAN(b))
        return JS_NAN;
    if (fx_inf(a) || fx_inf(b))
        return zero(a) || zero(b) ? JS_NAN : inf(neg);
    return number(scale(mag(fx_raw(a)), mag(fx_raw(b)), UNIT), neg);
}
JSValue fx_div(JSValue a, JSValue b)
{
    bool neg = fx_negative(a) ^ fx_negative(b);
    if (JS_VALUE_IS_NAN(a) || JS_VALUE_IS_NAN(b) || (fx_inf(a) && fx_inf(b)) ||
        (zero(a) && zero(b)))
        return JS_NAN;
    if (fx_inf(a) || zero(b))
        return inf(neg);
    if (fx_inf(b))
        return number(0, neg);
    return number(scale(mag(fx_raw(a)), UNIT, mag(fx_raw(b))), neg);
}
JSValue fx_mod(JSValue a, JSValue b)
{
    if (JS_VALUE_IS_NAN(a) || JS_VALUE_IS_NAN(b) || fx_inf(a) || zero(b))
        return JS_NAN;
    if (fx_inf(b))
        return a;
    return number(mag(fx_raw(a)) % mag(fx_raw(b)), fx_negative(a));
}
// IEEE bit conversions for host APIs and binary interchange.
static uint64_t shift(uint64_t n, int s)
{
    if (s >= 64)
        return UINT64_MAX;
    if (s >= 0)
        return n > (UINT64_MAX >> s) ? UINT64_MAX : n << s;
    if (s <= -64)
        return 0;
    return quotient((Wide){0, n}, UINT64_C(1) << -s);
}
JSValue fx_decode(uint64_t bits, int e, int f)
{
    int mask = (1 << e) - 1, exp = (bits >> f) & mask;
    uint64_t one = UINT64_C(1) << f, m = bits & (one - 1);
    bool neg = (bits >> (e + f)) & 1;
    if (exp == mask)
        return m ? JS_NAN : inf(neg);
    if (exp)
        m += one;
    else
        exp = 1;
    return number(shift(m, exp - (mask >> 1) - f + 16), neg);
}
static int top(uint64_t n)
{
    int i = 0;
    while (n >>= 1)
        i++;
    return i;
}
uint64_t fx_encode(JSValue v, int e, int f)
{
    uint64_t sign = (uint64_t)fx_negative(v) << (e + f), n = mag(fx_raw(v));
    int mask = (1 << e) - 1, bias = mask >> 1;
    if (JS_VALUE_IS_NAN(v) || fx_inf(v))
        return sign | ((uint64_t)mask << f) | ((uint64_t)JS_VALUE_IS_NAN(v) << (f - 1));
    if (!n)
        return sign;
    int k = top(n), exp = k - 16 + bias;
    if (exp <= 0)
        return sign | shift(n, f + bias - 17);
    if (exp >= mask)
        return sign | ((uint64_t)mask << f);
    return sign | (((uint64_t)(exp - 1) << f) + shift(n, f - k));
}
JSValue __JS_NewFloat64(double d)
{
    uint64_t u;
    memcpy(&u, &d, 8);
    return fx_decode(u, 11, 52);
}
double JS_VALUE_GET_FLOAT64(JSValue v)
{
    uint64_t bits = fx_encode(v, 11, 52);
    double d;
    memcpy(&d, &bits, 8);
    return d;
}

// QuickJS already validated the token and removed separators and prefixes.
// Half-step boundaries terminate after 17 decimal places. Keep a sticky tail.
JSValue fx_parse(const char *s, int base)
{
    bool neg = *s == '-';
    s += neg;
    uint64_t n = 0;
    if (base != 10) {
        for (; *s; s++) {
            unsigned d = *s <= '9' ? *s - '0' : (*s | 32) - 'a' + 10;
            n = n * base + d;
            if (n > SIGN / UNIT)
                return inf(neg);
        }
        return number(n * UNIT, neg);
    }
    int digits[32] = {0}, count = 0;
    int64_t point = 0;
    bool dot = false, sticky = false;
    for (; *s && *s != 'e' && *s != 'E'; s++) {
        if (*s == '.') {
            dot = true;
            continue;
        }
        if (!dot)
            point++;
        if (!count && *s == '0') {
            point--;
            continue;
        }
        if (count < 32)
            digits[count++] = *s - '0';
        else
            sticky |= *s != '0';
    }
    if (!count)
        return number(0, neg);
    if (*s) {
        s++;
        bool minus = *s == '-';
        if (minus || *s == '+')
            s++;
        int64_t exp = 0;
        while (*s && exp < INT64_C(10000000000))
            exp = 10 * exp + (*s++ - '0');
        point += minus ? -exp : exp;
    }
    if (point > 15)
        return inf(neg);
    if (point < -5)
        return number(0, neg);
    for (int i = 0; i < point; i++)
        n = n * 10 + digits[i];
    if (n > SIGN / UNIT)
        return inf(neg);
    uint64_t frac = 0;
    for (int i = 0; i < 17; i++) {
        int j = (int)point + i;
        frac = frac * 10 + (j < 0 ? 0 : digits[j]);
    }
    for (int i = (int)point + 17; i < count; i++)
        sticky |= digits[i] != 0;
    const uint64_t step = UINT64_C(1525878906250);
    uint64_t q = frac / step, r = frac % step;
    return number(n * UNIT + q + (r > step / 2 || (r == step / 2 && (sticky || (q & 1)))), neg);
}
void fx_print(char *buf, JSValue v)
{
    if (JS_VALUE_IS_NAN(v)) {
        strcpy(buf, "NaN");
        return;
    }
    if (fx_inf(v)) {
        strcpy(buf, fx_negative(v) ? "-Infinity" : "Infinity");
        return;
    }
    int64_t x = fx_raw(v);
    if (x < 0)
        *buf++ = '-';
    uint64_t a = mag(x), frac = a % UNIT;
    buf += sprintf(buf, "%llu", (unsigned long long)(a / UNIT));
    if (!frac)
        return;
    for (unsigned p = 1, s = 10;; p++, s *= 10) {
        uint64_t f = (frac * s + UNIT / 2) / UNIT;
        uint64_t delta = mag((int64_t)(f * UNIT) - (int64_t)(frac * s));
        if (delta * 2 < s || (delta * 2 == s && !(a & 1))) {
            sprintf(buf, ".%0*u", (int)p, (unsigned)f);
            return;
        }
    }
}

extern const int64_t fx_sine[], fx_arctan[], fx_logarithm[], fx_exponential[];
#define Q (INT64_C(1) << 48)
#define ONE raw(UNIT)
static int64_t interp(const int64_t *table, int i, uint64_t frac, uint64_t step)
{
    int64_t delta = table[i + 1] - table[i];
    int64_t offset = (int64_t)scale(mag(delta), frac, step);
    return table[i] + (delta < 0 ? -offset : offset);
}
// Q64 turns via the 112-bit reciprocal of tau. Retain precision even at 2^47.
static int64_t sine(uint64_t phase)
{
    return interp(fx_sine, phase >> 52, phase & ((UINT64_C(1) << 52) - 1), UINT64_C(1) << 52);
}
static JSValue trig(int64_t x, int op)
{
    uint64_t a = mag(x);
    uint64_t phase = a * FX_TAU_INV_HI + product(a, FX_TAU_INV_LO).hi;
    if (x < 0)
        phase = 0 - phase;
    int64_t s = sine(phase), c = sine(phase + (SIGN >> 1));
    if (op == FX_tan)
        return fx_div(raw(s), raw(c));
    int64_t t = op == FX_cos ? c : s;
    return number(shift(mag(t), -24), t < 0);
}
static JSValue angle(JSValue y, JSValue x)
{
    uint64_t a = mag(fx_raw(y)), b = mag(fx_raw(x));
    if (fx_inf(y) || fx_inf(x)) {
        a = fx_inf(y);
        b = fx_inf(x);
    }
    uint64_t lo = a < b ? a : b, hi = a > b ? a : b;
    uint64_t t = hi ? scale(lo, Q, hi) : 0;
    int64_t v = t == Q ? fx_arctan[1024] : interp(fx_arctan, t >> 38, t % (Q >> 10), Q >> 10);
    v *= 256;
    if (a > b)
        v = PI_Q / 2 - v;
    if (fx_negative(x))
        v = PI_Q - v;
    return number(shift(v, -32), fx_negative(y));
}
static int cmp_wide(Wide a, Wide b)
{
    if (a.hi != b.hi)
        return a.hi > b.hi ? 1 : -1;
    return (a.lo > b.lo) - (a.lo < b.lo);
}
static Wide plus(Wide a, Wide b) { return (Wide){a.hi + b.hi + (a.lo + b.lo < a.lo), a.lo + b.lo}; }
static uint64_t root(Wide target)
{
    uint64_t r = 0;
    for (uint64_t bit = SIGN; bit; bit >>= 1) {
        uint64_t n = r | bit;
        if (cmp_wide(product(n, n), target) <= 0)
            r = n;
    }
    return r + (r != UINT64_MAX && cmp_wide(target, plus(product(r, r), (Wide){0, r})) > 0);
}
static JSValue cube_root(int64_t x)
{
    Wide target = product(mag(x), UINT64_C(1) << 32);
    uint64_t r = 0;
    for (uint64_t bit = UINT64_C(1) << 31; bit; bit >>= 1) {
        uint64_t n = r | bit;
        if (cmp_wide(product(n * n, n), target) <= 0)
            r = n;
    }
    // nearest integer, using (r+1/2)^3 = r^3 + (12r^2+6r+1)/8
    Wide threshold =
        plus(product(r * r, r), (Wide){0, r * r + (r * r / 2) + (r % 2 * 4 + 6 * r + 1) / 8});
    return number(r + (cmp_wide(target, threshold) > 0), x < 0);
}
static int64_t qmul(int64_t x, int64_t y)
{
    int64_t v = (int64_t)scale(mag(x), mag(y), Q);
    return (x < 0) ^ (y < 0) ? -v : v;
}
// Interpolate using the local Taylor series around the table entry.
static int64_t log2q(uint64_t n)
{
    int k = top(n);
    uint64_t x = shift(n, 48 - k);
    int i = (int)((x - Q) >> 36);
    if (i == 4096)
        return (k - 15) * Q;
    int64_t base = Q + ((int64_t)i << 36);
    int64_t u = scale(x - base, Q, base);
    int64_t sq = qmul(u, u);
    return (k - 16) * Q + fx_logarithm[i] + qmul(u - sq / 2 + qmul(sq, u) / 3, LOG2E_Q);
}
static JSValue exp2q(int64_t x)
{
    if (x >= 47 * Q)
        return inf(false);
    if (x <= -17 * Q)
        return raw(0);
    int k = (int)(x / Q) - (x % Q < 0);
    uint64_t frac = x - k * Q;
    int64_t u = qmul(frac % (Q >> 12), LN2_Q);
    int64_t sq = qmul(u, u);
    int64_t m = qmul(fx_exponential[frac >> 36], Q + u + sq / 2 + qmul(sq, u) / 6);
    return number(shift(m, k - 32), false);
}
static JSValue natural_exp(int64_t x, int adjust)
{
    if (x > 35 * UNIT)
        return inf(false);
    if (x < -13 * UNIT)
        return raw(0);
    return exp2q(qmul(x * (Q / UNIT), LOG2E_Q) + adjust * Q);
}
static JSValue logarithm(uint64_t x, int op)
{
    if (!x)
        return inf(true);
    int64_t l = log2q(x);
    if (op == FX_log10)
        return number(scale(mag(l), UNIT, LOG2TEN_Q), l < 0);
    if (op != FX_log2)
        l = qmul(l, LN2_Q);
    return number(shift(mag(l), -32), l < 0);
}
JSValue fx_pow(JSValue a, JSValue b)
{
    int64_t x = fx_raw(a), y = fx_raw(b);
    if (zero(b))
        return ONE;
    if (JS_VALUE_IS_NAN(a) || JS_VALUE_IS_NAN(b))
        return JS_NAN;
    if (fx_inf(b)) {
        if (mag(x) == UNIT)
            return JS_NAN;
        return ((mag(x) > UNIT || fx_inf(a)) ^ fx_negative(b)) ? inf(false) : raw(0);
    }
    bool neg = fx_negative(a) && y % UNIT == 0 && ((y / UNIT) & 1);
    if (fx_inf(a) || zero(a))
        return (fx_inf(a) ^ (y < 0)) ? inf(neg) : number(0, neg);
    if (y % UNIT == 0) {
        uint64_t k = mag(y) / UNIT;
        JSValue result = ONE;
        if (y < 0)
            a = fx_div(ONE, a);
        while (k) {
            if (k & 1)
                result = fx_mul(result, a);
            k >>= 1;
            if (k)
                a = fx_mul(a, a);
        }
        return result;
    }
    if (x < 0)
        return JS_NAN;
    if (y == UNIT / 2)
        return number(root(product(x, UNIT)), false);
    int64_t l = log2q(x);
    uint64_t p = scale(mag(l), mag(y), UNIT);
    bool sign = (l < 0) ^ (y < 0);
    if (p > 48 * Q)
        return sign ? raw(0) : inf(false);
    return exp2q(sign ? -(int64_t)p : (int64_t)p);
}
JSValue fx_math(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv, int op)
{
    (void)self;
    (void)argc;
    JSValue a = JS_ToNumber(ctx, argv[0]);
    if (JS_IsException(a))
        return a;
    if (op == FX_atan2 || op == FX_pow) {
        JSValue b = JS_ToNumber(ctx, argv[1]);
        if (JS_IsException(b))
            return b;
        if (op == FX_pow)
            return fx_pow(a, b);
        if (JS_VALUE_IS_NAN(b) || JS_VALUE_IS_NAN(a))
            return JS_NAN;
        return angle(a, b);
    }
    if (JS_VALUE_IS_NAN(a))
        return a;
    bool neg = fx_negative(a);
    int64_t x = fx_raw(a);
    uint64_t n = mag(x);
    if (op == FX_abs)
        return neg ? fx_neg(a) : a;
    if (op == FX_sign)
        return zero(a) ? a : raw(neg ? -UNIT : UNIT);
    if (op == FX_atan)
        return angle(a, ONE);
    if (fx_inf(a)) {
        switch (op) {
        case FX_exp:
            return neg ? raw(0) : a;
        case FX_expm1:
            return neg ? raw(-UNIT) : a;
        case FX_tanh:
            return raw(neg ? -UNIT : UNIT);
        case FX_cosh:
            return inf(false);
        case FX_sqrt:
        case FX_log:
        case FX_log1p:
        case FX_log10:
        case FX_log2:
        case FX_acosh:
            return neg ? JS_NAN : a;
        case FX_sin:
        case FX_cos:
        case FX_tan:
        case FX_acos:
        case FX_asin:
        case FX_atanh:
            return JS_NAN;
        default:
            return a;
        }
    }
    if (!x && op != FX_cos && op != FX_cosh && op != FX_exp && op != FX_log && op != FX_log2 &&
        op != FX_log10 && op != FX_acos && op != FX_acosh)
        return a;
    switch (op) {
    case FX_trunc:
    case FX_floor:
    case FX_round:
    case FX_ceil: {
        uint64_t r = n % UNIT;
        bool up = op == FX_round ? r > UNIT / 2 || (r == UNIT / 2 && !neg)
                                 : r && ((neg && op == FX_floor) || (!neg && op == FX_ceil));
        return number(n - r + up * UNIT, neg);
    }
    case FX_fround:
        return fx_decode(fx_encode(a, 8, 23), 8, 23);
    case FX_f16round:
        return fx_decode(fx_encode(a, 5, 10), 5, 10);
    case FX_sin:
    case FX_cos:
    case FX_tan:
        return trig(x, op);
    case FX_sqrt:
        return x < 0 ? JS_NAN : number(root(product(n, UNIT)), false);
    case FX_cbrt:
        return cube_root(x);
    case FX_asin:
    case FX_acos: {
        if (n > UNIT)
            return JS_NAN;
        JSValue t = raw(root((Wide){0, UNIT * UNIT - n * n}));
        return op == FX_asin ? angle(a, t) : angle(t, a);
    }
    case FX_log:
    case FX_log10:
    case FX_log2:
        return x < 0 ? JS_NAN : logarithm(n, op);
    case FX_log1p:
        return x < -UNIT ? JS_NAN : logarithm((uint64_t)x + UNIT, op);
    case FX_exp:
        return natural_exp(x, 0);
    case FX_expm1:
        return fx_add(natural_exp(x, 0), ONE, true);
    case FX_sinh:
    case FX_cosh: {
        if (n > 35 * UNIT)
            return inf(op == FX_sinh && neg);
        JSValue v = fx_add(natural_exp(n, -1), natural_exp(-(int64_t)n, -1), op == FX_sinh);
        return neg && op == FX_sinh ? fx_neg(v) : v;
    }
    case FX_tanh: {
        JSValue t = n > 10 * UNIT ? raw(0) : natural_exp(-2 * (int64_t)n, 0);
        JSValue v = fx_div(fx_add(ONE, t, true), fx_add(ONE, t, false));
        return neg ? fx_neg(v) : v;
    }
    case FX_atanh: {
        if (n > UNIT)
            return JS_NAN;
        if (n == UNIT)
            return inf(neg);
        int64_t l = qmul(log2q(UNIT + n) - log2q(UNIT - n), LN2_Q);
        return number(shift(l, -33), neg);
    }
    case FX_asinh:
    case FX_acosh: {
        if (op == FX_acosh && x < UNIT)
            return JS_NAN;
        if (n > UINT64_C(1) << 40)
            return number(shift(qmul(log2q(n) + Q, LN2_Q), -32), neg);
        Wide t = product(n, n);
        if (op == FX_asinh)
            t = plus(t, (Wide){0, UNIT * UNIT});
        else {
            t.hi -= t.lo < UNIT * UNIT;
            t.lo -= UNIT * UNIT;
        }
        JSValue v = logarithm(n + root(t), FX_log);
        return neg ? fx_neg(v) : v;
    }
    default:
        abort();
    }
}
JSValue fx_minmax(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv, int maximum)
{
    (void)self;
    JSValue result = inf(maximum);
    for (int i = 0; i < argc; i++) {
        JSValue v = JS_ToNumber(ctx, argv[i]);
        if (JS_IsException(v))
            return v;
        int c = fx_compare(v, result);
        if (JS_VALUE_IS_NAN(v) || c == (maximum ? 1 : -1) || (!c && fx_negative(v) != maximum))
            result = v;
    }
    return result;
}
JSValue fx_hypot(JSContext *ctx, JSValueConst self, int argc, JSValueConst *argv)
{
    (void)self;
    Wide total = {0, 0};
    bool nan = false, infinite = false, overflow = false;
    for (int i = 0; i < argc; i++) {
        JSValue v = JS_ToNumber(ctx, argv[i]);
        if (JS_IsException(v))
            return v;
        nan |= JS_VALUE_IS_NAN(v);
        infinite |= fx_inf(v);
        uint64_t n = mag(fx_raw(v));
        total = plus(total, product(n, n));
        overflow |= total.hi >= (SIGN >> 1);
    }
    if (infinite)
        return inf(false);
    if (nan)
        return JS_NAN;
    return overflow ? inf(false) : number(root(total), false);
}

// Exact decimal digits, rounded at the requested decimal place.
// mode 0 = fixed fraction, 1 = scientific, 2 = significant digits.
void fx_format(char *out, JSValue v, int precision, int mode)
{
    char data[144] = {0};
    uint64_t x = mag(fx_raw(v));
    if (fx_raw(v) < 0)
        *out++ = '-';
    int point = sprintf(data + 1, "%llu", (unsigned long long)(x / UNIT));
    sprintf(data + 1 + point, "%016llu", (unsigned long long)((x % UNIT) * UINT64_C(152587890625)));
    memset(data + 1 + point + 16, '0', sizeof(data) - 1 - point - 16);
    data[0] = '0';
    char *digits = data + 1;
    if (mode && x) {
        while (*digits == '0') {
            digits++;
            point--;
        }
    }
    int len = mode ? precision : point + precision;
    if (digits[len] >= '5') {
        int i = len;
        while (i && digits[i - 1] == '9')
            digits[--i] = '0';
        if (i)
            digits[i - 1]++;
        else {
            *--digits = '1';
            point++;
            if (!mode)
                len++;
        }
    }
    bool scientific = mode == 1 || (mode == 2 && (point > len || point <= -6));
    int exponent = point - 1;
    if (scientific)
        point = 1;
    if (point <= 0)
        *out++ = '0';
    for (int i = point < 0 ? point : 0; i < len; i++) {
        if (i == point)
            *out++ = '.';
        *out++ = i < 0 ? '0' : digits[i];
    }
    if (scientific)
        sprintf(out, "e%+d", exponent);
    else
        *out = 0;
}
