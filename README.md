# fiixed-js

A fork of [QuickJS-NG](https://github.com/quickjs-ng/quickjs/tree/39a6f2e4de51be053328c2b54faf710b7f49ca79)
for deterministic game simulations. JavaScript Number uses signed Q48.16. The
library, qjs and qjsc share the same representation and math implementation.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
build/qjs -e 'print(0.1 + 0.2, Math.sin(Math.PI/2), Date.now())'
build/fixed-rollback --bench
build/qjs --allow-host fixed/benchmark.js
```

See [the simulation guide](fixed/README.md) for the C API, precision,
rollback, tests and compatibility. Use `--allow-host` for the REPL, local
module imports or OS modules. Rebuild native callers and recompile bytecode.

---

# ⚡️ QuickJS - A mighty JavaScript engine

## Overview

QuickJS is a small and embeddable JavaScript engine. It aims to support the latest
[ECMAScript] specification.

This project is a _fork_ of the [original QuickJS project] by Fabrice Bellard and Charlie Gordon, after it went dormant, with the intent of reigniting its development.

## Getting started

Head over to the [project website] for instructions on how to get started and more
documentation.

## Authors

[@bnoordhuis], [@saghul], and many more [contributors].

[ECMAScript]: https://tc39.es/ecma262/
[original QuickJS project]: https://bellard.org/quickjs
[@bnoordhuis]: https://github.com/bnoordhuis
[@saghul]: https://github.com/saghul
[contributors]: https://github.com/quickjs-ng/quickjs/graphs/contributors
[project website]: https://quickjs-ng.github.io/quickjs/
