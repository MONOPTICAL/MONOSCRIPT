# 07. Call libc directly

Call three native functions with different argument layouts and pass a MONOSCRIPT callback to C.

## Run

Use Linux x86-64 with the libc layout used in [main.ms](main.ms).

```bash
ms run main.ms
```

## Output

```text
strlen: 12
qsort: 3 7 19 42
gmtime_r: 2001-9-9
struct tm takes 56 bytes
```

## How it works

`[extern]c("c")` declares the libc functions. The size of `struct tm` depends on the platform ABI.

| Function | What crosses the boundary |
|---|---|
| `strlen` | A NUL-terminated string from `cstr`. |
| `qsort` | The address from `data(numbers)` and a comparison function from `callback(ascending)`. |
| `gmtime_r` | Addresses from `addr` and a record laid out with `@repr(C)`. |

Native functions run in the host process. Check signatures, record layouts and buffer sizes against the target C headers before changing an `unsafe` block.

## Try it

Change the numbers passed to `qsort` and rerun the example. Compare the direct call with [a WebAssembly plugin](../08-plugin/README.md).

[All examples](../README.md) · [Source](main.ms) · [C FFI](../../LANGUAGE.md#c-ffi)
