# 08. Run a WebAssembly plugin

Blur and invert an image in C, then handle a trapped memory access, a loop and an abort.

## Run

Use Linux with [Zig](https://ziglang.org/download/) in `PATH` and an `ms` build with Wasmtime.

```bash
ms plugin build image.ms image.c
ms run main.ms
```

## Output

The final lines show how the host handles three failures.

```text
now the plugin attacks:
  wild write: module left its own memory
  endless loop: module worked for too long
  abort: module crashed
the program is still alive
```

## How it works

The build command reads [image.ms](image.ms) and compiles [image.c](image.c) to `image.wasm`. The declaration repeats the C signatures, and the library itself is ordinary C. The compiler embeds the WebAssembly bytes when it builds the host.

Each call gets fresh guest memory and a limited execution budget. The host copies the picture into that memory and copies it back after the call, so `blur` can change it in place. After a failed call the picture stays as it was.

The number that `blur` returns belongs to the library. The host reads its meaning from the C code: 1 is a lack of memory.

## Try it

Change the image in [main.ms](main.ms) and run it again. If you change the C implementation or its declaration, rebuild the plugin first. See the [MonoVM guide](../../monovm/README.md) for other guest languages.

[All examples](../README.md) · [Source](main.ms) · [Plugins](../../LANGUAGE.md#plugins)
