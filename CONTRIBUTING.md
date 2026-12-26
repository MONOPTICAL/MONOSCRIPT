# Contributing to MONOSCRIPT

Bug reports, fixes, tests and documentation are welcome.

## Before you start

- **Small fix:** open a pull request right away.
- **New syntax, a change in language behavior or a new public `mono.*` function:** open an issue first. Show the code you want to write and explain why the current way is not enough.

## Reporting a bug

Include the output of `ms --version`, your OS, the smallest `.ms` program that shows the bug, and what you expected.

`Compiler bug: invalid code was generated` is always our bug. Please report it with the program attached.

## Building

See [Build from source](README.md#build-from-source).

For the lexer, parser and type checks you need only CMake and a C++20 compiler:

```bash
cmake -B build-frontend -DCMAKE_BUILD_TYPE=Release -DCMAKE_DISABLE_FIND_PACKAGE_LLVM=TRUE
cmake --build build-frontend
ctest --test-dir build-frontend --output-on-failure
```

Tests that run programs are skipped in this build.

## Where things are

| Path | What is inside |
|---|---|
| `src/lexer`, `src/parser` | source text to AST |
| `src/visitors` | types, effects and other checks |
| `src/runtime` | LLVM code generation |
| `src/CLI` | commands, REPL, test runner |
| `mono/std` | standard library |
| `mono/mono.toml` | signatures of the runtime functions |
| `monosafe` | contract proofs with Z3 |
| `monovm` | WebAssembly plugins |
| `tests` | all tests |

## Tests

A bug fix needs a test that fails without the fix. A feature needs tests for valid code and for the errors it reports.

Most tests are single `.ms` files in `tests/frontend`. The expected result is a comment:

```
// expect-output: 3
[i32]main()
|   echo("" + (1 + 2))
|   return 0
```

```
// expect-error: 5
[i32]main()
|   i32 wide = 300
|   echo("" + wide)
|   i8 small = wide
|   return 0
```

The number is the line of the error. All directives are listed at the top of [test_runner.cpp](src/CLI/test_runner.cpp).

```bash
./ms --run_tests diagnostics                  # only tests with this in the path
ctest --test-dir build --output-on-failure    # everything
cmake --build build --target test-matrix      # after changes to casts or numeric types
```

Pull requests are not tested automatically, so run `ctest` yourself and say in the pull request what you ran.

## Standard library

- Every public declaration needs an English comment right above it. The VS Code extension shows it, and the `std-docs` test checks it.
- Do not rename or remove public names: existing programs use them.
- Describe new functions in [LANGUAGE.md](LANGUAGE.md).

## Pull requests

1. Branch from `dev` and open the pull request against `dev`, not `main`.
2. Keep one topic per pull request, without unrelated formatting.
3. Follow the style of the file you are editing.
4. Update `LANGUAGE.md` if the language changed, and `CHANGELOG.md` if users will notice.
5. Explain what was wrong or missing, and how you checked the result.

## License

By contributing, you agree that your work is distributed under the [GNU LGPL v2.1](LICENSE).