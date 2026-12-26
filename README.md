<div align="center">

<a href="https://github.com/MONOPTICAL/MONOSCRIPT">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset=".github/logo/logo-white.svg">
    <img src=".github/logo/logo-black.svg" alt="MONOSCRIPT" width="460">
  </picture>
</a>

**A small, statically typed language for scripts, plugins and automation. Checked before it runs, compiled with LLVM.**

<img src=".github/readme/tagline.svg" alt="reads like a script · runs like C · fails gracefully" width="860">

[Install](#install) · [Quick start](#quick-start) · [Projects](#projects) · [Language guide](LANGUAGE.md) · [Performance](#performance) · [Status](#status)

![status](https://img.shields.io/badge/status-early%20development-ffb224?style=flat-square)
![LLVM](https://img.shields.io/badge/compiled%20with-LLVM-3f3f46?style=flat-square&logo=llvm)
![license](https://img.shields.io/badge/license-LGPL%202.1-3f3f46?style=flat-square)

</div>

<br>

<p align="center">
  <img src=".github/readme/hero.svg" alt="A MONOSCRIPT plugin that flags Kubernetes pods with too many restarts, and its output" width="860">
</p>

<br>

> [!WARNING]
> MONOSCRIPT is still in early development. Not recommended for production yet. 

MONOSCRIPT is a small, statically typed language that **reads like a script and runs like C**. Write a plugin in a few minutes, run it instantly through the JIT, or compile it to a native executable. The compiler checks types, purity and narrowing before anything runs, so the bug in the branch nobody tested never makes it to production.

The same program as the animation above is in [`tests/frontend/examples/restarts.ms`](tests/frontend/examples/restarts.ms).

- **Script-short.** Type inference, no boilerplate, `ms run file.ms` and you're done.
- **Checked before it runs.** Static types, no silent narrowing, `@pure` enforced by the compiler.
- **Strict where it matters.** Turn on `@strict` for one function, not for the whole project.
- **Fails gracefully.** Errors are values, and even runtime panics can be caught.
- **Native speed.** LLVM backend: a JIT for development, real executables for deployment.
- **Easy to extend.** Call C libraries from MONOSCRIPT with [extern and unsafe](LANGUAGE.md#c-ffi), or add runtime functions in D through TOML.

The full tour of types, syntax, modules and the standard library is in [LANGUAGE.md](LANGUAGE.md). Small commented programs, each with its own explanation, are in [examples](examples) (in Russian).

## Why another language?

Plugins for security and infrastructure tooling get written in a hurry, often in the middle of an incident, and then run unattended for months.

Python is great for the hurry and bad for the months: a typo in an untested branch waits until 3 a.m. to fire. C++ or Rust would catch it, but nobody wants to fight a systems language for a 40-line port scanner.

MONOSCRIPT sits in between. You write it like a script, the compiler checks it like a systems language, and LLVM turns it into native code.

## Install

The fastest path is a [release build](https://github.com/MONOPTICAL/MONOSCRIPT/releases). You do not need LLVM or a D compiler for that.

**Linux x86_64**

```bash
curl -fsSL https://raw.githubusercontent.com/MONOPTICAL/MONOSCRIPT/main/scripts/install.sh | sh
```

The script installs into `~/.local` by default. Add `~/.local/bin` to `PATH` if the installer asks. It needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36). `ms` needs the Boehm GC library: `sudo apt install libgc1` on Debian/Ubuntu, `gc` on Fedora and Arch. Programs that use `mono.net.http` also need libcurl and CA certificates: `libcurl4 ca-certificates` on Debian/Ubuntu, `libcurl ca-certificates` on Fedora, `curl ca-certificates` on Arch.

**Windows x64** (PowerShell)

```powershell
irm https://raw.githubusercontent.com/MONOPTICAL/MONOSCRIPT/main/scripts/install.ps1 | iex
```

`ms run` works after install. `ms --compile` needs `gcc` on `PATH`, for example from MSYS2 UCRT64: `pacman -S mingw-w64-ucrt-x86_64-gcc`.

Run the same command again to update. What changed is in [CHANGELOG.md](CHANGELOG.md). To install a certain version, set `MONOSCRIPT_VERSION=0.3.0` first (`$env:MONOSCRIPT_VERSION = "0.3.0"` in PowerShell).

To remove a release install:

```bash
curl -fsSL https://raw.githubusercontent.com/MONOPTICAL/MONOSCRIPT/main/scripts/install.sh | sh -s -- --uninstall
```

```powershell
& ([scriptblock]::Create((irm https://raw.githubusercontent.com/MONOPTICAL/MONOSCRIPT/main/scripts/install.ps1))) -Uninstall
```

## Quick start

Write `hello.ms`:

```go
[i32]main()
|   echo("hello from MONOSCRIPT")
|   return 0
```

Run it through the JIT:

```bash
ms run hello.ms
```

Or build a native executable:

```bash
ms --compile hello hello.ms
```

On Linux, `ms --compile` needs `gcc`. The resulting binary uses the installed `libm_std`, which links to system Boehm GC. It loads libcurl on the first HTTP request. On Windows, compiled programs are standalone `.exe` files.

`ms` with no file opens a REPL. `ms test file.ms` runs `@test` functions. `ms --help` and `ms --version` print the rest.

Everything after the file goes to the program (`ms run hello.ms a b`). Read those arguments with `os.args()` from `mono.core.os`. Compiler flags come first: `ms --timings run hello.ms` shows where the compile time goes.

From a clone of this repository, run the restart checker from the top of this page:

```bash
ms run tests/frontend/examples/restarts.ms
```

```
⚠ worker-2b1d restarted 14 times
skip: expected a decimal integer
```

More working programs live in [`tests/frontend/examples`](tests/frontend/examples): packets, unit tests, generics.

## Projects

One file is enough for a script. When it grows, make it a project:

```bash
ms new myapp
cd myapp
ms run
```

```
myapp/
├── monoscript.toml
├── src/
│   ├── main.ms
│   └── greeting.ms
├── tests/
│   └── greeting_test.ms
└── examples/
    └── hello.ms
```

| Command | What it does |
|---|---|
| `ms new NAME`, `ms init` | create a project in a new folder or in the current one |
| `ms run`, `ms run -- a b` | run it, with arguments after `--` |
| `ms build` | build a native executable into `build/` |
| `ms test` | run every `@test` in the project |
| `ms check` | check the code without running it |
| `ms clean` | delete `build/` |

**Libraries get only what you allow.** A dependency is another project on disk, and the manifest says what it may do:

```toml
[dependencies]
utils = { path = "../utils", effects = ["fs.read"] }
```

If `utils` also tries to write a file, the program doesn't build:

```
error: [E0423] Package 'utils' has no permission for effect 'fs.write' in utils::save
  --> /home/you/utils/src/utils.ms:4:15
  │
4 │ |   return fs.writeFile("notes.txt", text)
  │               ^^^^^^^^^^^^^^^^^^^^^^^^^^^^
```

This is checked at compile time. `fs.read` covers all files: limits by folder don't exist yet.

**Names don't collide.** Everything from `utils` is called `utils.Item` or `utils.load()`, so your own `Item` can stay.

There is no package registry yet, only local paths. The full manifest is in the [language guide](LANGUAGE.md#projects).

## The compiler has your back

<p align="center">
  <img src=".github/readme/errors.svg" alt="Two compiler errors: a @pure function calling echo, and an implicit i32 to i8 narrowing" width="860">
</p>

`ms` rejects both of these before the program runs. The current diagnostics also show the file, a caret and a hint; the rules are the same:

**`@pure` is checked, not a comment.** A pure function can't print, can't touch globals and can't modify its arguments.

**Nothing narrows behind your back.** `i8 → i32` happens on its own. `i32 → i8` needs `->i8`, so you always see where data can be lost.

**Strictness is per function.** Quick code stays quick. Code that matters gets `@strict`: no implicit casts and no inference, only in that function.

```go
[i32]quick()
|   i8 small = 5
|   i32 wide = small          // widens on its own
|   return wide

[i32]careful() @strict
|   i8 small = 5
|   i32 wide = small->i32     // here you have to say it
|   return wide
```

**You can see the nesting.** Blocks are marked with `|`, so the shape of the code sits right there in the left margin. No invisible whitespace rules and no brace hunting.

## Failing without falling over

A plugin that crashes on one bad line of input is a plugin nobody trusts. Something that can fail returns `result<T>`, and `?` lets you unwrap it, fall back or bail out. Runtime panics such as an out-of-bounds index can be caught too:

```go
use mono.core.parse

[i32]main()
|   port ^= parse.int32("80x")? else 8080      // bad input, falls back to 8080
|
|   attempt
|   |   array<i32> rows = [port]
|   |   echo("" + rows[9])               // out of bounds
|   panic info
|   |   echo(info.message + " at line " + info.line)
|   return 0
```

```
index 9 out of bounds (len 1) at line 7
```

## What you get

The language already has functions, modules, arrays, maps, structs, generics, lambdas, pipes, enums, `match` and `result<T>`. The standard library is usable and still settling:

| Module | What it covers |
|---|---|
| `mono.core.strings`, `parse`, `math`, `bytes` | text, numbers, checked arithmetic, binary data |
| `mono.text.utf8`, `mono.text.unicode` | code points, safe slices, case and normalization |
| `mono.encoding` | hex, Base64, Base64url |
| `mono.fmt` | number bases, fixed decimals, alignment |
| `mono.log` | log records with levels and fields |
| `mono.core.fs`, `path`, `os`, `time` | files, paths, arguments, clocks |
| `mono.core.arrays`, `maps`, `collections`, `option` | sorting, search, grouping, sets, queues, optional fields |
| `mono.random` | repeatable numbers for tests, secure bytes from the system |
| `mono.json`, `mono.csv` | JSON, JSON Lines and CSV, whole or in parts |
| `mono.net.tcp`, `mono.net.udp` | blocking IPv4 and IPv6 sockets, line and block reads |
| `mono.net.url` | parse and build URLs, relative links, query parameters |
| `mono.net.http`, `mono.net.httpserver` | HTTP and HTTPS client, HTTP/1.1 server |
| `mono.tests` | `assert`, `assert_eq`, `assert_panics` |

Import a module with `use`, then call through its namespace. The public names are in [LANGUAGE.md](LANGUAGE.md#standard-library-modules).

Unit tests live next to the code. From a clone of this repository:

```bash
ms test tests/frontend/examples/unit_tests.ms
```

C libraries are available through [`extern` and `unsafe`](LANGUAGE.md#c-ffi). Tasks and channels are in [LANGUAGE.md](LANGUAGE.md#tasks).

The VS Code extension [MONOSCRIPT Language Support](https://github.com/MONOPTICAL/MONOSCRIPT-vscode) adds highlighting, `|` indentation, diagnostics, completion, hover, go to definition, rename, inlay hints, formatting and run/compile commands.

## How it works

<p align="center">
  <img src=".github/readme/pipeline.svg" alt="hello.ms goes through the lexer, parser, checks and LLVM, then either runs in the JIT or becomes a native executable" width="860">
</p>

The same front end feeds both modes: `ms run` JIT-compiles and runs, and `ms --compile` produces a native executable. Memory is managed by a garbage collector (Boehm), and references are never null.

## Build from source

You'll need CMake 3.24+, a C++20 compiler, LLVM, `gcc` and Boehm GC. Linux also needs `dmd` and libcurl 7.62+ headers (`libcurl4-openssl-dev` on Debian/Ubuntu). Windows source builds use MSYS2 UCRT64 and `ldc2`. CMake downloads a checksum-pinned libcurl and links it statically with Windows Schannel. The release workflow builds with LLVM 22.

The HTTP tests use Python 3, the OpenSSL command line and loopback connections. Run `python3 -I tests/http_client.py ./ms` to test JIT and native programs with a temporary local CA. `tests/http_features.py` and `tests/http_server.py` test the rest of the client and the server the same way, `tests/http_unix.py` tests the client over a Unix socket on Linux. See the [HTTP client example](examples/06-network/README.md#http-client). `tests/monodocker.py` tests [monodocker](packages/monodocker/README.md) with a fake Docker Engine.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The `ms` binary is written to the repository root, so use `./ms run hello.ms` until you install it. `cmake --install build --prefix ~/.local` lays out the same tree as the release scripts.

For [MONOSAFE](monosafe/README.md), install the Z3 development files before configuring (Debian/Ubuntu `libz3-dev`). CMake uses Soufflé when available. Pass `-DMS_REQUIRE_SOUFFLE=ON` to require it. The release packages include Z3. Use `ms --verify FILE` for analysis alone, or `ms --verify-strict --timings run FILE` to check before running.

After a full build, `ctest --test-dir build --output-on-failure` runs the language suite, test-runner checks and CLI path tests. You can also run `./ms --run_tests`. Runtime cases exercise JIT and native execution with and without optimization.

The compiler checks the LLVM IR it generates on every run and build. `Compiler bug: invalid code was generated` means a bug in MONOSCRIPT, not in your program: please report it with the program attached.

To build and test only the frontend, without LLVM or a D compiler:

```bash
cmake -B build-frontend -DCMAKE_BUILD_TYPE=Release -DCMAKE_DISABLE_FIND_PACKAGE_LLVM=TRUE
cmake --build build-frontend
ctest --test-dir build-frontend --output-on-failure
```

Runtime cases are skipped in this configuration. Test expectations are comments inside the `.ms` files; see [the test runner](src/CLI/test_runner.cpp) for supported directives.

## Performance

**In short:** a compiled MONOSCRIPT program runs about **1.4× slower than C** on average. That's in the same league as Go and **2.6× faster than Node**.

<p align="center">
  <img src=".github/readme/bench-summary.svg" alt="Average time relative to C: Go 1.4×, MONOSCRIPT 1.4×, Node 3.6×" width="860">
</p>

### What is compared

Sixteen small programs, each written the same way in every language: same algorithm, same input, same output. Before timing anything, the runner checks that all versions print exactly the same thing.

| | Version | How it runs |
|---|---|---|
| **MONOSCRIPT** | this repo, LLVM 22 | native binary from `ms --compile` |
| C | gcc 16.2 (and clang 21.1) | `-O2`, the 1× baseline |
| Go | 1.27 | `go build` |
| Node | 24.19 | V8 JIT |

<p align="center">
  <img src=".github/readme/bench-detail.svg" alt="Table of all 16 benchmarks: each cell shows how many times slower than C each language is, and its time" width="860">
</p>

### What this tells you

- **Plain number crunching is in C territory.** `loops`, `mandelbrot`, `sort` and `sieve` land near gcc and clang. LLVM is doing its job.
- **Bounds checks, maps and allocation still cost.** `matmul`, `mapstr`, `parse`, `scan` and `bintree` stay behind C. Every array and string index is checked at runtime.
- **Calls have a price.** Every call carries the panic channel and a stack-depth check, which is what lets `panic` handlers catch errors from deep inside. Recursion-heavy `fib` pays for that.
- **`builder` is a library cost, not a language ceiling.** After `StringBuilder.append(string)` started copying bytes in a block, it sits at about 2.7× gcc instead of an order of magnitude behind.

These numbers are from 19 December 2026, commit `bf11944` plus local changes, after the `StringBuilder` fix. The machine was noisy: treat ratios as the signal, not a tenth of a millisecond.

<details>
<summary><b>All numbers</b>: mean wall time in milliseconds</summary>

<br>

| Benchmark | What it does | MONOSCRIPT | C gcc | C clang | Go | Node |
|---|---|---:|---:|---:|---:|---:|
| `fib` | `fib(32)`, recursive | **49** | 13 | 17 | 33 | 161 |
| `loops` | 50M iterations of integer math | **459** | 563 | 479 | 805 | 5 251 |
| `strings` | 2M string concatenations | **252** | 573 | 611 | 571 | 871 |
| `sort` | quicksort of 2M items | **465** | 526 | 406 | 437 | 1 038 |
| `mandelbrot` | 1000×1000 grid, 200 iterations, `f64` | **381** | 398 | 358 | 397 | 451 |
| `spectral` | spectral norm, n=1500 | **347** | 297 | 301 | 489 | 578 |
| `matmul` | 400×400 `array<array<f64>>` | **170** | 86 | 56 | 128 | 434 |
| `sieve` | primes up to 20M | **480** | 421 | 423 | 391 | 752 |
| `mapint` | `map<i64, i64>`: 1M inserts, 2M lookups | **683** | 438 | 400 | 829 | 1 423 |
| `mapstr` | `map<string, i64>`: 1M increments | **618** | 304 | 283 | 289 | 802 |
| `bintree` | binary trees, depth 16 | **1 720** | 1 015 | 900 | 1 067 | 664 |
| `structs` | 500k structs, methods, 40 passes | **251** | 175 | 175 | 254 | 1 754 |
| `parse` | 300k lines: `strings.split` and `parse.int32` | **396** | 220 | 268 | 387 | 793 |
| `scan` | 8 MiB string, 8 byte scans | **120** | 63 | 83 | 138 | 896 |
| `builder` | 4 MiB through `StringBuilder` | **25** | 9.2 | 8.0 | 15 | 176 |
| `copyinto` | overlapping `copyInto` of 1 MiB | **232** | 175 | 174 | 230 | 440 |

Measured with [hyperfine](https://github.com/sharkdp/hyperfine): 2 warmup runs, at least 5 timed runs, process start included. Linux 7.2.15+kali-amd64, 19 December 2026, commit `bf11944` plus local changes. Averages are geometric means of the time relative to gcc.

</details>

## Status

MONOSCRIPT is young and the syntax can still change. Here's where it stands:

- [x] Numbers, strings, casts, `if` / `for` / `while`
- [x] Functions, recursion, modules, `@strict`, `@pure`, `@entry`
- [x] Arrays, maps, structs with methods
- [x] Generics, lambdas, pipes, enums, `match`, overloading, namespaces
- [x] `result<T>`, `?`, `? else`, `attempt`, panic handlers and `finally`
- [x] Garbage collection, runtime errors with line numbers
- [x] JIT, native executables, REPL, `@test`
- [x] C FFI (`extern`, `unsafe`)
- [x] [Sandboxed C plugins](LANGUAGE.md#plugins) in WebAssembly (Linux)
- [x] Tasks and channels
- [x] [Projects](#projects) and local dependencies with declared effects
- [x] Standard library: files, paths, JSON, CSV, Unicode text, time, logging, TCP/UDP, HTTP client and server
- [ ] Stable standard library API
- [ ] Null safety
- [ ] Embedding and sandboxing

Sandboxing is still open. Until then, MONOSCRIPT is a checked scripting language.

## License

[GNU LGPL v2.1](LICENSE). Use it freely and embed it without opening your own code. Changes to the engine itself stay open.

<br>

<div align="center">
  <sub>MONOSCRIPT isn't trying to beat the big languages. It's trying to make small programs people can trust.</sub>
</div>
