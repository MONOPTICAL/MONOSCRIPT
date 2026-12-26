# Changelog

The release workflow puts the section of a version into its release notes.

## Unreleased

- `mono.net.http` works over Unix sockets: `Request.unixSocket` holds the path. Redirects are not followed there.
- `os.env(name)` in `mono.core.os` reads an environment variable. The module now imports `mono.core.option`, so a program that uses it cannot declare its own top-level struct `Option`.
- `packages/monodocker`: a read-only client of Docker Engine with `ping`, `version` and `containers`. `fromEnv` finds the socket by `DOCKER_HOST`.

## 0.3.0

### Upgrading from 0.2.0

Every public function of the 0.2.0 standard library is still there. Four things can change an existing program:

- An explicit cast now keeps its type inside a larger expression. For a `u16` with the value 65535, `cstr(w->i16)` gave `65535` and now gives `-1`. The same goes for casts in a row, for array elements, fields and call results. Before, 4811 of 17731 checked combinations of types and places gave a wrong value or did not compile.
- A `@strict` function has to declare its effects: `[i32]main() @strict @effects(io.stdout)`. `ms --fix-effects file.ms` adds the declarations.
- Casting something that is not a number, such as a string, is a compile error. Use `mono.core.parse`.
- There are new reserved words: `extern`, `finally`, `isize`, `late`, `ptr`, `unsafe`, `unset` and `usize`. A top-level function also cannot be called `addr`, `callback`, `data`, `ensures`, `load`, `ptrAdd`, `requires`, `sizeof` or `store`. In a namespace or a struct the names of this second group are free.

### Language

- Pipes: `text |> strings.trim |> parse.int32`, with `_` for another position and `|!>` to pass the value on unchanged.
- `match` over enums and `result<T>`. The compiler names the cases that are missing.
- Function contracts: `requires`, `ensures` and `old(...)`, checked at run time.
- Effects: the compiler knows what a function touches, `@effects(fs.read)` sets the limit. `ms --effects` shows them.
- `finally` in `attempt`, `late` fields with `defined` and `unset`, `Option<T>`.
- Calls to C libraries with `[extern]`, `unsafe`, `ptr<T>` and `@repr(C)`, and `comptime if` for code of one system.
- `make`, `reserve`, `capacity`, `resize` and `copyInto` for arrays.
- After `?` the expression goes on: `load()?.name`, `load()?.items[0]`.
- `true->i32` works without parentheses. Comments and empty lines can stand before `else`, `panic` and `finally`.

### Tools

- MONOSAFE: `ms --verify` proves contracts, index bounds and casts with Z3 before the program runs, `--verify-strict` rejects everything that is not proven.
- Projects: `ms new`, `init`, `run`, `build`, `test`, `check` and `clean`, with dependencies that get only the effects you allow.
- Plugins: `ms plugin build` wraps a C library into a sandboxed `.wasm` module, MonoVM runs it. Linux only for now.
- Errors show the line, a caret and a hint.

### Standard library

- Network: `mono.net.tcp`, `udp` with IPv6, timeouts and cancellation, `mono.net.url`, an HTTP and HTTPS client `mono.net.http` and an HTTP/1.1 server `mono.net.httpserver`.
- Data: `mono.json` with JSON Lines and a streaming writer, `mono.csv`, `mono.encoding` for hex and Base64, `mono.core.bytes`.
- Text: `mono.core.strings`, `parse`, `mono.fmt`, and `mono.text.utf8` and `mono.text.unicode` with the tables of Unicode 18.
- Files and time: `mono.core.fs`, `path`, durations, a monotonic clock and RFC 3339 dates.
- `mono.log`, `mono.random`, sets, deques, priority queues, stable sorting and searching, checked integer arithmetic.
- Every public function has a description in English. The VS Code extension shows it on hover.

### Installation

- The installers check the new version before they replace the old one, and leave the old one in place if something fails.
- `install.sh` works as root in rootless containers, and `install.ps1` can update while `ms` is running.
- The Linux package needs glibc 2.35 or newer, for example Ubuntu 22.04 or Debian 12.
