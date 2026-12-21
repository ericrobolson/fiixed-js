# Embedding fiixed-js

## Numbers

One unit is 65,536 raw steps. Every finite Number is a multiple of
1/65,536, in the inclusive range −140737488355328 to
140737488355327.9999847412109375. Small integers retain the QuickJS int32
tag. NaN, ±Infinity and negative zero have separate tags. BigInt stays
independent. Bitwise operators still apply JavaScript's 32-bit conversions.

Decimal parsing, multiplication, division and binary interchange round to
nearest with ties to even. Overflow produces signed infinity. Remainder
follows the dividend. Math.round keeps JavaScript's tie rule toward +∞.
Number.EPSILON and Number.MIN_VALUE both equal one step. Number.MAX_SAFE_INTEGER
is 140737488355327. This changes comparisons and termination conditions
in code written for binary64. For example, adding 0.000001 will never move
a coordinate. Use integer ticks, carry fractional remainders, and choose
world units that keep squared distances in range.

### C interface

```c
JSValue speed = JS_NewFloat64(ctx, 0.1);
double host_speed;
int64_t raw;
if (JS_ToFloat64(ctx, &host_speed, speed) < 0 ||
    JS_ToFixed(ctx, &raw, speed) < 0)
    return JS_EXCEPTION;
JSValue restored = JS_NewFixed(ctx, raw);
```

JS_NewNumber and JS_NewFloat64 decode IEEE binary64 into Q48.16. In the
example raw is 6554 and host_speed is 0.100006103515625. The same input
bits give the same conversion. Host calculations before the call can still
differ between machines. Binary64 has fewer significant bits than the raw
payload, so converting Number.MAX_VALUE to double and back gives Infinity.
Use raw values for exact finite state. JS_ToFixed coerces like Number
conversion, rejects non-finite values with RangeError, and returns zero
for either zero sign. Save exceptional tags separately if they matter.

Float typed arrays and DataView keep IEEE storage. JS reads quantize to
the fixed grid. For portable network data use explicitly ordered bytes,
such as DataView with a fixed littleEndian argument. Decimal text produced
by String and JSON round-trips finite values within this fork except for
the sign of zero. JSON converts non-finite values to null. Store 64-bit
seeds and raw integers as bytes or strings outside JS Number.

## Simulation and rollback

[examples/rollback.c](../examples/rollback.c) runs 100,000 ticks at 60 Hz
and restores tick 37,501 in a new runtime. It checks final position, RNG,
time and a rolling position hash of `8849bdbff9650403`.

1. Set time with JS_SetSimulationTime(rt, ns). The clock is signed nanoseconds
   since the Unix epoch, initially zero. Date.now() uses whole milliseconds,
   local time is UTC and performance.now() uses the simulation epoch.
   Derive each tick from the tick index to avoid cumulative time drift.
2. Create the context and load the game. Use JS_SetRandomSeed(ctx, seed).
   Each context has a xorshift64* stream starting at 1. Seed zero maps to 1.
   Math.random() takes the top 16 output bits and returns a value in [0,1).
   The runtime's separate entropy callback still seeds internal hash tables.
3. At a tick boundary, drain jobs in a defined order. Save the game state,
   tick, JS_GetRandomState(ctx) and JS_GetSimulationTime(rt). Keep ordered
   inputs for subsequent ticks.
4. Restore time, recreate the context, load identical code and explicit game
   state, call JS_SetRandomState(ctx, state) after initialization, then replay.
   Closures, queued jobs and arbitrary heap state are outside the checkpoint.

The default context omits shared memory, Atomics, WeakRef and
FinalizationRegistry. The default CLI accepts an entry script and prints
output. It omits OS modules, automatic filesystem imports, workers, process
arguments and explicit GC. Opt into host functionality with `qjs --allow-host`
or JS_SetHostAccess(rt, true) before context creation. In the library the
embedder still registers module loaders, OS facilities and bindings. Explicit
JSRuntimeOptions clock callbacks take precedence over simulation time.

These defaults help replay. They do not provide a security sandbox. Restrict
native bindings, module sources, resource usage and untrusted code separately.
Never deserialize untrusted bytecode. The value layout and serialized format
changed. Rebuild embedders and run this fork's qjsc on all scripts.

## Implementation and validation

The C arithmetic and decimal conversions adapt Forge's
`projects/mvf-engine/runtime/sim/fixed.cpp`. The generator adapts the
sine and arctangent approach from `projects/grim-dark/tools/generate_trig_lut.py`.
No Forge checkout is required. Native 128-bit and portable two-word paths
share one rounding convention. Configure with `-DFX_PORTABLE=ON` to force
the latter. This is the fallback on compilers without native 128-bit integers.

The generated files contain 4,096 intervals for sine, log2 and exp2, and
1,024 for arctangent. Trig uses radians, a 112-bit reciprocal of tau and
integer interpolation. Fractional powers use log2 and exp2 with extra
precision. Integral powers use repeated squaring with Q48.16 rounding at
each multiplication. Large exponents can amplify rounding. Tangent near
a pole and inverse functions near their domain limits are sensitive to
input quantization. Square root and hypot use integer roots.

Normal builds use checked-in C data. Run these commands in a Python
environment for regeneration or high-precision checks.

```sh
python3 -m pip install mpmath==1.3.0
python3 fixed/generate.py --check
python3 fixed/verify.py build/qjs
# After intentional generator changes
cmake --build build --target fixed-tables
cmake --build build --target check-fixed-tables
```

The reference suite checks 6,000 arithmetic and decimal round trips plus
256 samples per function. The observed maximum error against rounded
high-precision results was one step for sine and cosine, zero for atan,
sqrt, log, exp and power with exponent 1.5. Those are sample results.
See verify.py for domains. They do not bound error for all inputs.

### Compatibility checks

```sh
build/api-test
build/run-test262 -t 1 -c tests.conf
git submodule update --init --checkout --depth 1 test262
build/run-test262 -t 1 -c test262.conf -d test262/test/built-ins/Math \
    -d test262/test/built-ins/Number -d test262/test/language/expressions/exponentiation
```

At the pinned revision, the upstream runner reported 0/143 errors but
printed three script failures. bug1735.js assumes 1e300 is finite,
test_builtin.js expects binary64 spacing for sumPrecise, and test_language.js
expects an integer beyond the fixed range. The selected Test262 run reported
65 failures among 711 tests. Major differences include collapsed near-zero
inputs, overflow, decimal precision, Number constants and transcendental
rounding. The fork does not claim ECMAScript binary64 conformance.

The replay fixture exercises a specific workload. A lockstep game should
also hash its complete canonical state, order entity updates and inputs
explicitly, avoid host-dependent callbacks and keep simulation code separate
from rendering, audio and wall-clock scheduling. Date internals, native
bindings and binary array utilities still contain some floating-point code.
