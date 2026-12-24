# 08. Run a WebAssembly plugin

Blur and invert an image in C, then handle a trapped memory access, a loop, an abort and an explicit plugin error.

## Run

Use Linux with [Zig](https://ziglang.org/download/) in `PATH` and an `ms` build with Wasmtime.

```bash
ms plugin build image.ms image.c
ms run main.ms
```

## Output

The final lines show how the host handles four failures.

```text
now the plugin attacks:
  wild write: module left its own memory, code -1
  endless loop: module worked for too long, code -1
  abort: module crashed, code -1
  own error: plugin returned error 13, code 13
the program is still alive
```

## How it works

The build command reads [image.ms](image.ms), generates a C wrapper and compiles [image.c](image.c) to `image.wasm`. The compiler embeds the WebAssembly bytes when it builds the host.

Each call gets fresh guest memory and a limited execution budget. The host copies the input into that memory and copies the result back. A positive code comes from the C function. A failed call returns `-1`.

The host still checks the output length in `checked` before drawing. A plugin can return malformed data even when it completes successfully.

## Try it

Change the image in [main.ms](main.ms) and run it again. If you change the C implementation or its declaration, rebuild the plugin first. See the [MonoVM guide](../../monovm/README.md) for other guest languages.

[All examples](../README.md) · [Source](main.ms) · [Plugins](../../LANGUAGE.md#plugins)
