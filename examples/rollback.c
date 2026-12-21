/* Save only explicit game state at a tick boundary. No pending jobs or closures. */
#include "quickjs.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    int64_t position, ns;
    uint64_t rng, hash;
} Snapshot;

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "failed at line %d: %s\n", __LINE__, #x);                              \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
static Snapshot simulate(Snapshot state, int first, int end)
{
    JSRuntime *rt = JS_NewRuntime();
    CHECK(rt);
    JS_SetSimulationTime(rt, state.ns);
    JSContext *ctx = JS_NewContext(rt);
    CHECK(ctx);
    JS_SetRandomState(ctx, state.rng);
    const char *source = "(function step(x, input) {"
                         "const t = performance.now()/1000;"
                         "if (Date.now() !== Math.floor(performance.now())) throw Error('clock');"
                         "const speed = Math.hypot(input, 0.75);"
                         "const dx = Math.cos(t)*speed + Math.sin(t*2) + (Math.random()-0.5)*0.25;"
                         "const next = x + dx/60;"
                         "return Math.max(-8, Math.min(8, next));"
                         "})";
    JSValue step = JS_Eval(ctx, source, strlen(source), "game.js", JS_EVAL_TYPE_GLOBAL);
    CHECK(!JS_IsException(step));
    for (int i = first; i < end; ++i) {
        JS_SetSimulationTime(rt, (int64_t)i * 1000000000 / 60);
        JSValue args[] = {JS_NewFixed(ctx, state.position), JS_NewInt32(ctx, (i / 90) % 3 - 1)};
        JSValue result = JS_Call(ctx, step, JS_UNDEFINED, 2, args);
        CHECK(!JS_IsException(result));
        CHECK(!JS_ToFixed(ctx, &state.position, result));
        JS_FreeValue(ctx, result);
        state.hash = (state.hash ^ (uint64_t)state.position) * UINT64_C(1099511628211);
    }
    CHECK(!JS_IsJobPending(rt));
    state.rng = JS_GetRandomState(ctx);
    state.ns = JS_GetSimulationTime(rt);
    JS_FreeValue(ctx, step);
    JS_FreeContext(ctx);
    JS_FreeRuntime(rt);
    return state;
}
int main(int argc, char **argv)
{
    Snapshot start = {0, 0, 42, UINT64_C(14695981039346656037)};
    clock_t begin = clock();
    Snapshot full = simulate(start, 0, 100000);
    if (argc > 1 && !strcmp(argv[1], "--bench"))
        printf("100000 ticks: %.3f CPU seconds\n", (double)(clock() - begin) / CLOCKS_PER_SEC);
    Snapshot checkpoint = simulate(start, 0, 37501);
    Snapshot replay = simulate(checkpoint, 37501, 100000);
    CHECK(full.position == replay.position && full.hash == replay.hash);
    CHECK(full.ns == replay.ns && full.rng == replay.rng);
    CHECK(full.hash == UINT64_C(0x8849bdbff9650403));
    printf("100000 ticks %016" PRIx64 "\n", full.hash);
    return 0;
}
