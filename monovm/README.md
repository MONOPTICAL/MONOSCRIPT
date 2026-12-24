# MonoVM plugins

MonoVM runs WebAssembly functions inside a MONOSCRIPT program. The host passes data by value and receives a `result<T>`. Guest memory, execution time and access to host services are restricted.

## Requirements

Use Linux with an `ms` build that includes Wasmtime. Install [Zig](https://ziglang.org/download/) on `PATH` or set `ZIG` to its executable path. Zig compiles and links the wrapper, including when the implementation comes from another toolchain.

To build `ms` from source, unpack the Linux [Wasmtime C API](https://github.com/bytecodealliance/wasmtime/releases) so that `build/wasmtime/include/wasmtime.h` and `build/wasmtime/lib/libwasmtime.so` exist. Alternatively, pass `-DWASMTIME_DIR=/path/to/wasmtime` when [configuring CMake](../README.md#build-from-source). Look for `MonoVM: on` in the configuration output.

## Run

Start in an empty directory for the sum example below. For a complete program in the repository, see the [image plugin](../examples/08-plugin/README.md).

### Declare the interface

Save this declaration as `math.ms`. The library name determines the output filename.

```ms
[extern]math("math.wasm")
|   [result<i32>]sum(array<u8>: data)
```

```bash
ms plugin build math.ms
```

The command generates `math_plugin.h` with the C prototypes and `math_plugin.c` with the wrapper. Both files are regenerated on each build. Keep the implementation in a separate file.

### Implement the function

Save the following as `math.c`. Return zero after writing a successful result to `out`. Return a positive error code for an empty input.

```c
#include "math_plugin.h"

int32_t math_sum(const uint8_t* data, uint32_t data_len, int32_t* out) {
    if (data_len == 0) return 1;
    *out = 0;
    for (uint32_t i = 0; i < data_len; i++) *out += data[i];
    return 0;
}
```

```bash
ms plugin build math.ms math.c
```

Additional sources and compiler flags can follow the implementation, for example `ms plugin build lz.ms lz.c lz4/lz4.c -Ilz4`.

### Call the plugin

Save the host program as `main.ms` next to `math.ms` and `math.wasm`.

```ms
use math

[i32]main()
|   array<u8> data = [97, 98, 99]
|   result<i32> r = math.sum(data)
|   if r.ok: echo("sum " + r.value)
|   else: eecho(r.error + ", code " + r.code)
|   return 0
```

```bash
ms run main.ms
```

## Output

```text
sum 294
```

Change the array to `[]` to exercise error code 1. The host can inspect `r.code` and `r.error` without reading `r.value`.

## How it works

1. [The plugin builder](../src/CLI/plugin.cpp) generates the wrapper and invokes Zig for `wasm32-wasi`.
2. [Code generation](../src/runtime/codegen/Plugins.cpp) embeds the WebAssembly module for `ms run` and `ms --compile`. A compiled executable no longer reads the original `.wasm` file.
3. [The runtime](../mono/std/core/plugin.d) packs arguments into bytes. [The bridge](bridge.cpp) and [MonoVM](monovm.cpp) load the module through Wasmtime and give each call fresh guest memory. Guest globals reset between calls.
4. The host copies back the result. A positive code comes from the implementation. Code `-1` indicates a failed call, such as a trap, an invalid output or an exceeded limit.

### Data layout

| MONOSCRIPT | C parameter |
|---|---|
| `i8`, `i16`, `i32`, `i64` | Corresponding fixed-width signed integer from `stdint.h` |
| `u8`, `u16`, `u32`, `u64` | Corresponding fixed-width unsigned integer |
| `float`, `f64` | `float`, `double` |
| `string` | NUL-terminated `const char*` |
| `array<u8>` | `const uint8_t* data, uint32_t data_len` |

Return one of these types or `void` inside `result<T>`. Numeric outputs use a pointer. For string and byte array outputs, write at most `out_cap` bytes to `out` and set `*out_len`. Pointers are valid only for the duration of the call. Follow the generated header for the exact signature.

### Limits

| Resource | Behavior |
|---|---|
| Input and output | Separate 64 KiB windows. The packed input includes length fields and other arguments. |
| Guest linear memory | Up to 16 MiB. Allocation can fail. |
| Execution | 500 million Wasmtime fuel units per call. Exhaustion returns `module worked for too long`. |
| Invalid memory access or stack exhaustion | A trap becomes a failed result. |
| Standard output and files | The wrapper discards `printf` output and file opens fail. |
| Other host services | Unsupported imports, such as sockets or random data, prevent loading. |

Check the shape and meaning of returned data before using it. The [image example](../examples/08-plugin/README.md) checks pixel count before drawing. These restrictions apply to the guest. Ordinary MONOSCRIPT and direct [C FFI](../LANGUAGE.md#c-ffi) run in the host process.

## Other guest languages

Keep `math.ms` and `main.ms` unchanged. Choose one implementation of `math_sum`, rebuild `math.wasm` and run `ms run main.ms` again. A different toolchain can supply a wasm32 object or static archive that exports the same C ABI and has no unsupported runtime imports.

### C++

Save as `math.cpp`. The builder selects C++ for `.cpp`, `.cc` and `.cxx` files and disables exceptions.

```cpp
#include "math_plugin.h"

int32_t math_sum(const uint8_t* data, uint32_t data_len, int32_t* out) {
    if (data_len == 0) return 1;
    auto sum = int32_t{0};
    for (uint32_t i = 0; i < data_len; ++i) sum += data[i];
    *out = sum;
    return 0;
}
```

```bash
ms plugin build math.ms math.cpp
```

### Zig

Save as `math.zig`. The exported function must match the generated C declaration.

```zig
export fn math_sum(data: [*]const u8, data_len: u32, out: *i32) i32 {
    if (data_len == 0) return 1;
    var sum: i32 = 0;
    for (data[0..data_len]) |byte| sum += byte;
    out.* = sum;
    return 0;
}
```

```bash
ms plugin build math.ms math.zig
```

### Rust

Save as `math.rs` and build a static library for wasm32. Install the target once with `rustup target add wasm32-unknown-unknown`.

```rust
#[no_mangle]
pub unsafe extern "C" fn math_sum(data: *const u8, data_len: u32, out: *mut i32) -> i32 {
    if data_len == 0 { return 1; }
    let bytes = std::slice::from_raw_parts(data, data_len as usize);
    *out = bytes.iter().map(|&b| b as i32).sum();
    0
}
```

```bash
rustc --edition=2021 --target wasm32-unknown-unknown --crate-type staticlib -O -C panic=abort -o libmath.a math.rs
ms plugin build math.ms libmath.a
```

### D

Save as `math.d`. Use LDC with `-betterC` to avoid a D runtime dependency.

```d
extern(C) int math_sum(const(ubyte)* data, uint data_len, int* result)
{
    if (data_len == 0) return 1;
    *result = 0;
    foreach (b; data[0 .. data_len]) *result += b;
    return 0;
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
| `Plugin ... has no function ...` | Rebuild after changing the interface. |
| `a plugin call can always fail` | Wrap the declared return type in `result<...>`. |
| `could not run 'zig'` | Put Zig on `PATH` or set `ZIG` to its executable. |
| `asks for host functions` | Check which system services the guest runtime imports. |

The [tools example](example/) demonstrates several result types. With Zig 0.17.1, rebuilding its stdio calls can leave an unresolved `fd_close` import. In that case the host reports a loading error. The sum example above uses no guest I/O.

[Language guide](../LANGUAGE.md#plugins) · [Image plugin](../examples/08-plugin/README.md) · [Runtime limits](monovm.h)
