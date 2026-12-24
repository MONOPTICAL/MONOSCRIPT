# MONOSCRIPT examples

Each directory contains a runnable program, its expected output and a small exercise. Start with word counting or pick a topic from the table.

## Run

[Install MONOSCRIPT](../README.md#install) and put `ms` on your `PATH`. From the repository root, enter the example directory before running its commands.

```bash
cd examples/01-words
ms run main.ms
```

To build an executable, run `ms --compile app main.ms` in the same directory. Run `./app` on Linux or `.\app.exe` on Windows. The examples show program output and omit the final status line printed by `ms run`.

## Examples

| Program | Topics |
|---|---|
| [01. Count words](01-words/README.md) | Strings, pipes, maps, sorting and closures |
| [02. Read a configuration file](02-config/README.md) | JSON, `result<T>`, fallback values and cleanup |
| [03. Evaluate arithmetic expressions](03-calculator/README.md) | Structs, enums, recursion and function tables |
| [04. Check function contracts](04-contracts/README.md) | `requires`, `ensures`, effects and MONOSAFE |
| [05. Distribute work across tasks](05-tasks/README.md) | Worker threads, channels and task failures |
| [06. Serve HTTP over TCP](06-network/README.md) | Loopback connections and socket lifetimes |
| [07. Call libc directly](07-ffi/README.md) | Native pointers, callbacks and record layout |
| [08. Run a WebAssembly plugin](08-plugin/README.md) | Guest memory, execution limits and error codes |
| [09. Split a bill and test a module](09-modules-tests/README.md) | Imports, overloads, visibility and unit tests |

## Requirements

- Example 02 creates and removes `config_example_tmp` in the working directory. Start with that name unused.
- Example 04 uses [MONOSAFE](../monosafe/README.md) for the optional static checks.
- Example 06 needs permission to open loopback sockets.
- Examples 07 and 08 target Linux. Build the plugin in 08 with Zig before running the host. See [MonoVM](../monovm/README.md) for the Wasmtime requirement.

[Language guide](../LANGUAGE.md) · [Compiler test programs](../tests/frontend/examples)
