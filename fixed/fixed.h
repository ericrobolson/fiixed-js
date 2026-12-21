#ifndef FI_FIXED_H
#define FI_FIXED_H
#include "../quickjs.h"
#define UNIT INT64_C(65536)
static inline int64_t fx_raw(JSValueConst v)
{
#ifdef JS_CHECK_JSVALUE
    return JS_VALUE_GET_INT(v);
#else
    return JS_VALUE_GET_TAG(v) == JS_TAG_FIXED  ? v.u.fixed
           : JS_VALUE_GET_TAG(v) <= JS_TAG_NULL ? JS_VALUE_GET_INT(v) * UNIT
                                                : 0;
#endif
}
static inline bool fx_inf(JSValueConst v)
{
    return JS_VALUE_GET_TAG(v) == JS_TAG_POS_INF || JS_VALUE_GET_TAG(v) == JS_TAG_NEG_INF;
}
static inline bool fx_negative(JSValueConst v)
{
    return fx_raw(v) < 0 || JS_VALUE_GET_TAG(v) == JS_TAG_NEG_ZERO ||
           JS_VALUE_GET_TAG(v) == JS_TAG_NEG_INF;
}
JSValue fx_parse(const char *, int);
void fx_print(char *, JSValueConst);
void fx_format(char *, JSValue, int, int);
int fx_compare(JSValueConst, JSValueConst);
JSValue fx_add(JSValue, JSValue, bool);
JSValue fx_mul(JSValue, JSValue);
JSValue fx_div(JSValue, JSValue);
JSValue fx_mod(JSValue, JSValue);
JSValue fx_pow(JSValue, JSValue);
JSValue fx_neg(JSValue);
JSValue fx_math(JSContext *, JSValueConst, int, JSValueConst *, int);
JSValue fx_hypot(JSContext *, JSValueConst, int, JSValueConst *);
JSValue fx_minmax(JSContext *, JSValueConst, int, JSValueConst *, int);
uint64_t fx_encode(JSValueConst, int, int);
JSValue fx_decode(uint64_t, int, int);
enum {
    FX_abs,
    FX_floor,
    FX_ceil,
    FX_round,
    FX_sqrt,
    FX_acos,
    FX_asin,
    FX_atan,
    FX_atan2,
    FX_cos,
    FX_exp,
    FX_log,
    FX_pow,
    FX_sin,
    FX_tan,
    FX_trunc,
    FX_sign,
    FX_cosh,
    FX_sinh,
    FX_tanh,
    FX_acosh,
    FX_asinh,
    FX_atanh,
    FX_expm1,
    FX_log1p,
    FX_log2,
    FX_log10,
    FX_cbrt,
    FX_f16round,
    FX_fround
};
#endif
