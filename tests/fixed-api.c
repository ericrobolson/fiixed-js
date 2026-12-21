#include "quickjs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "%d: %s\n", __LINE__, #x);                                             \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
int main(void)
{
    JSRuntime *rt = JS_NewRuntime();
    JSContext *ctx = JS_NewContext(rt);
    CHECK(ctx);
    int64_t raw;
    double d;
    JSValue v = JS_NewFloat64(ctx, 0.1);
    CHECK(!JS_ToFixed(ctx, &raw, v) && raw == 6554);
    CHECK(!JS_ToFloat64(ctx, &d, v) && d == 6554.0 / 65536);
    CHECK(!JS_ToFixed(ctx, &raw, JS_NewNumber(ctx, 0.5 / 65536)) && !raw);
    CHECK(!JS_ToFixed(ctx, &raw, JS_NewFixed(ctx, INT64_MIN)) && raw == INT64_MIN);
    CHECK(!JS_ToFixed(ctx, &raw, JS_NewFixed(ctx, INT64_MAX)) && raw == INT64_MAX);
    CHECK(JS_ToFixed(ctx, &raw, JS_NAN) < 0);
    JS_FreeValue(ctx, JS_GetException(ctx));
    JS_SetRandomSeed(ctx, 0);
    CHECK(JS_GetRandomState(ctx) == 1);
    JS_SetSimulationTime(rt, INT64_C(1234567890));
    JS_FreeContext(ctx);
    ctx = JS_NewContext(rt);
    CHECK(ctx);
    const char *clock_test =
        "Date.now() === 1234 && performance.now() === 1234.56789 && performance.timeOrigin === 0";
    v = JS_Eval(ctx, clock_test, strlen(clock_test), "clock.js", 0);
    CHECK(JS_IsBool(v) && JS_ToBool(ctx, v));
    JSValue values[] = {JS_NewFixed(ctx, INT64_MAX),  JS_NewFixed(ctx, INT64_MIN),
                        JS_NewNumber(ctx, -0.0),      JS_NAN,
                        JS_NewFloat64(ctx, INFINITY), JS_NewFloat64(ctx, -INFINITY)};
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        size_t size;
        uint8_t *data = JS_WriteObject(ctx, &size, values[i], 0);
        CHECK(data && size > 1);
        JSValue copy = JS_ReadObject(ctx, data, size, 0);
        CHECK(JS_IsSameValue(ctx, values[i], copy));
        data[0] = 30; /* upstream format */
        CHECK(JS_IsException(JS_ReadObject(ctx, data, size, 0)));
        JS_FreeValue(ctx, JS_GetException(ctx));
        js_free(ctx, data);
    }
    JS_FreeContext(ctx);
    JS_FreeRuntime(rt);
    return 0;
}
