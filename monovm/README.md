# MonoVM plugins

MonoVM runs WebAssembly functions inside a MONOSCRIPT program. The host copies data in, calls an ordinary C function and copies the result back as a `result<T>`. Guest memory, execution time and access to host services are restricted.

## Requirements

Use Linux with an `ms` build that includes Wasmtime. Install [Zig](https://ziglang.org/download/) on `PATH` or set `ZIG` to its executable path. Zig compiles and links the wrapper, including when the implementation comes from another toolchain.

To build `ms` from source, unpack the Linux [Wasmtime C API](https://github.com/bytecodealliance/wasmtime/releases) so that `build/wasmtime/include/wasmtime.h` and `build/wasmtime/lib/libwasmtime.so` exist. Alternatively, pass `-DWASMTIME_DIR=/path/to/wasmtime` when [configuring CMake](../README.md#build-from-source). Look for `MonoVM: on` in the configuration output.

## Run

Start in an empty directory for the sum example below. For a complete program in the repository, see the [image plugin](../examples/08-plugin/README.md).

### Take a library

Save the following as `math.c`. It is plain C and knows nothing about MONOSCRIPT.

```c
int sum(const unsigned char* data, int size) {
    int total = 0;
    for (int i = 0; i < size; i++) total += data[i];
    return total;
}
```

### Declare its functions

Save this declaration as `math.ms`. Function names and parameters are the same as in C. The block name `math` is only a namespace, and the library name determines the output filename.

```ms
[extern]math("math.wasm")
|   [result<i32>]sum(array<u8>: data, i32: size)
```

```bash
ms plugin build math.ms math.c
```

Only `math.wasm` is written. Additional sources and compiler flags can follow, for example `ms plugin build lz.ms lz.c lz4/lz4.c -Ilz4`.

### Call the plugin

Save the host program as `main.ms` next to `math.ms` and `math.wasm`.

```ms
use math

[i32]main()
|   array<u8> data = [97, 98, 99]
|   result<i32> r = math.sum(data, len(data))
|   if r.ok: echo("sum " + r.value)
|   else: eecho(r.error)
|   return 0
```

```bash
ms run main.ms
```

## Output

```text
sum 294
```

## How it works

1. [The plugin builder](../src/CLI/plugin.cpp) generates the wrapper and invokes Zig for `wasm32-wasi`.
2. [Code generation](../src/runtime/codegen/Plugins.cpp) embeds the WebAssembly module for `ms run` and `ms --compile`. A compiled executable no longer reads the original `.wasm` file.
3. [The runtime](../mono/std/core/plugin.d) packs the arguments into one buffer. [The bridge](bridge.cpp) and [MonoVM](monovm.cpp) load the module through Wasmtime, give each call fresh guest memory and copy the buffer there. Guest globals reset between calls.
4. The function reads and changes its arguments inside the guest. After a successful call the host copies the arrays and the answer back. After a failed call the arrays stay as they were.

### Types

| MONOSCRIPT | C |
|---|---|
| `i8`, `i16`, `i32`, `i64` | Signed integer of that size. `int` and `long` are `i32` |
| `u8`, `u16`, `u32`, `u64` | Unsigned integer of that size. `size_t` is `u32` |
| `float`, `f64` | `float`, `double` |
| `string` | `const char*`, ends with NUL |
| `array<T>` of numbers | `T*`. The length is not passed |

Return a number, `string` or `void` inside `result<T>`. A returned `char*` is copied up to its NUL and may be static or allocated: guest memory disappears after the call, so nothing has to be freed. `NULL` becomes a failed result.

An array never grows. When a function writes an answer of unknown size, pass a large enough array and its size, as in C. Passing one array twice passes the same pointer twice.

Structures, pointers to pointers and callbacks cannot be declared. Write a small C function around them and declare that one.

### Limits

| Resource | Behavior |
|---|---|
| Arguments | All of them live in guest memory. If they do not fit, the call fails with `plugin arguments do not fit in its memory`. |
| Guest linear memory | Up to 16 MiB by default. [`[plugins]` in `monoscript.toml`](../LANGUAGE.md#plugin-memory) changes it. Allocation can fail. |
| Execution | 500 million Wasmtime fuel units per call. Exhaustion returns `module worked for too long`. |
| Native stack | 1 MiB, separate from the stack of the program. Too deep recursion returns `module ran out of stack`. |
| Invalid memory access | A trap becomes a failed result. |
| Standard output and files | The wrapper discards `printf` output and file opens fail. |
| Other host services | Unsupported imports, such as sockets or random data, prevent loading. |

Check the shape and meaning of returned data before using it. These restrictions apply to the guest. Ordinary MONOSCRIPT and direct [C FFI](../LANGUAGE.md#c-ffi) run in the host process.

## Other guest languages

Keep `math.ms` and `main.ms` unchanged. Choose one implementation of `sum`, rebuild `math.wasm` and run `ms run main.ms` again. A different toolchain can supply a wasm32 object or static archive that exports the same C ABI and has no unsupported runtime imports.

### C++

Save as `math.cpp`. The builder selects C++ for `.cpp`, `.cc` and `.cxx` files and disables exceptions. Declared functions need `extern "C"`.

```cpp
extern "C" int sum(const unsigned char* data, int size) {
    int total = 0;
    for (int i = 0; i < size; i++) total += data[i];
    return total;
}
```

```bash
ms plugin build math.ms math.cpp
```

### Zig

Save as `math.zig`.

```zig
export fn sum(data: [*]const u8, size: i32) i32 {
    var total: i32 = 0;
    for (data[0..@intCast(size)]) |byte| total += byte;
    return total;
}
```

```bash
ms plugin build math.ms math.zig
```

### Rust

Save as `math.rs` and build a static library for wasm32. Install the target once with `rustup target add wasm32-unknown-unknown`.

```rust
#[no_mangle]
pub unsafe extern "C" fn sum(data: *const u8, size: i32) -> i32 {
    std::slice::from_raw_parts(data, size as usize).iter().map(|&b| b as i32).sum()
}
```

```bash
rustc --edition=2021 --target wasm32-unknown-unknown --crate-type staticlib -O -C panic=abort -o libmath.a math.rs
ms plugin build math.ms libmath.a
```

### D

Save as `math.d`. Use LDC with `-betterC` to avoid a D runtime dependency.

```d
extern(C) int sum(const(ubyte)* data, int size)
{
    int total = 0;
    foreach (b; data[0 .. size]) total += b;
    return total;
}
```

```bash
ldc2 -mtriple=wasm32-unknown-unknown -betterC -O2 -c math.d -of=math.o
ms plugin build math.ms math.o
```

## Troubleshooting

| Diagnostic | Action |
|---|---|
| `Plugin ... not found` | Build the module next to its declaration. |
| `Plugin ... has no function ...` | Rebuild after changing the declaration or updating `ms`. |
| `there is no C function ...` | Use the C name in the declaration. In C++ add `extern "C"`. |
| `the types of ... differ` | Compare the declaration with the C signature. |
| `a plugin call can always fail` | Wrap the declared return type in `result<...>`. |
| `could not run 'zig'` | Put Zig on `PATH` or set `ZIG` to its executable. |
| `asks for host functions` | Check which system services the guest runtime imports. |

The [tools example](example/) demonstrates several result types.

[Language guide](../LANGUAGE.md#plugins) · [Image plugin](../examples/08-plugin/README.md) · [Runtime limits](monovm.h)
