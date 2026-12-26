# MONOSCRIPT language guide

Write a single `.ms` file, check it with `ms` and run it through the JIT or compile it to a native executable. See [installation](README.md#install) for setup and [examples](examples/README.md) for complete programs.

| Topic | Sections |
| --- | --- |
| Getting started | [First program](#first-program) · [CLI](#compiler-commands) · [Source files](#source-files) |
| Values | [Types](#data-types) · [Declarations](#typing) · [Arrays](#array-length-and-capacity) · [Copying](#copying-array-elements) |
| Expressions | [Operators](#operators) · [Pipes](#pipes) · [Control flow](#control-structures) · [Multiline strings](#multi-line-strings) |
| Functions | [Functions](#functions) · [Generics](#generic-functions) · [Function parameters](#passing-functions) · [Lambdas](#lambdas) · [Overloads](#overloading) |
| Checks | [Contracts](#function-contracts) · [MONOSAFE](#optional-monosafe-analysis) · [Labels](#labels) · [Effects](#effects) · [Tests](#testing) |
| Data modeling | [Structs](#structs) · [Optional fields](#late-fields-and-option) · [Enums](#enums) · [Match](#match) · [Modules](#modules) |
| Execution | [Errors and panics](#errors-without-crashes) · [Tasks](#tasks) · [C FFI](#c-ffi) · [Plugins](#plugins) |
| Library | [Module index](#standard-library-modules) · [Standard streams](#standard-streams) · [Arguments](#command-line-arguments) · [Files](#files) · [Networking](#networking) · [JSON](#json) |

## First program

Save the following as `hello.ms`. The function returns the process exit code. A leading `|` marks one level of nesting.

```ms
use mono.core.os

[i32]main()
|   args ^= os.args()
|   if len(args) == 0: echo("Hello, world!")
|   else: echo("Hello, " + args[0] + "!")
|   return 0
```

```bash
ms hello.ms
ms run hello.ms Ada
ms --compile hello hello.ms
```

The first command checks the file without running it. The second prints `Hello, Ada!` followed by the JIT exit status. The third builds a native executable. Run `./hello Ada` on Linux or `.\hello.exe Ada` on Windows. See [build requirements](README.md#quick-start) for linker and runtime dependencies.

## Compiler commands

Put compiler flags before the file. In `ms run hello.ms --timings` the script receives `--timings` as an argument. Use `ms --timings run hello.ms` to measure compilation.

| Command | Purpose |
| --- | --- |
| `ms` | Open the REPL in a terminal or read source code from standard input. |
| `ms FILE` | Parse the file, resolve imports and check types and effects. |
| `ms run FILE [ARGS...]` | Run through the JIT. Its status line goes to stdout. Use a compiled executable for a clean data stream. |
| `ms --compile OUT FILE` | Build a native program. Both build and run support `--offOptimization`. |
| `ms test FILE` | Run the program’s `@test` functions, including imported tests. Supply a file path. |
| `ms --target windows FILE` | Check platform-specific code. The other supported target is `linux`. |
| `ms --tokens FILE`, `ms --ast FILE`, `ms --semantic FILE` | Inspect the compiler stages. |
| `ms --effects FILE`, `ms --effects-json FILE` | Inspect inferred [effects](#effects). |
| `ms --verify FILE`, `ms --verify-strict FILE` | Run [MONOSAFE](monosafe/README.md) when available. |
| `ms --help`, `ms --version` | Show available flags or the compiler version. |

## Source files

- Use ASCII identifiers. Strings and comments can contain UTF-8. A UTF-8 byte order mark at the beginning of a file is accepted.
- Write `//` for a line comment or enclose a block in `/*` and `*/`.
- Use one `|` per block level. Spaces and tabs separate tokens. An inline branch takes a single statement after `:`.
- Define a parameterless `main` or mark a function with `@entry`. The entry point returns `i32` or `void`. Read command-line arguments with [`os.args()`](#command-line-arguments).
- Import modules with `use`. A module can contain functions, types, constants and namespaces. See [Modules](#modules) for visibility rules.

## Data types

### Primitive types

- `i1` — boolean, `true` and `false`
- `i8`, `i16`, `i32`, `i64` — signed integers
- `u8`, `u16`, `u32`, `u64` — unsigned integers. Division, `%`, comparison and `shr` work without sign
- `float` — 32-bit floating-point numbers
- `f64` — 64-bit floating-point numbers
- `string` — immutable UTF-8 bytes with a stored length. Embedded NUL bytes are rejected. Escapes in quotes are `\n`, `\t`, `\r`, `\f`, `\b`, `\'`, `\"` and `\\`. Any other one is an error. `bytes.toString()` and `stream.readText()` return an error for invalid UTF-8. `input()`, `fs.readFile` and `substr` keep the bytes as they are
- `char` — one byte, such as `'a'` or `'\n'`. `s[i]`, `for c in s` and `len(s)` work in bytes
- `isize`, `usize` — signed and unsigned pointer-sized integers (`i64` and `u64` on the supported 64-bit targets)
- `void` — absence of a return value

### Containers and structs

- `array<T>` — arrays
- `map<K, V>` — key-value mappings
- `struct` — user-defined structures such as `[struct]Stack<T>`

The target type supplies the arguments of a generic struct. For example, `Stack<i32> s = Stack()` selects `i32`. A field default or a return type can supply the same context. A plain field of type `T` starts with the type's default value, such as zero, an empty string, an empty collection or a new struct.

The compiler checks a separate specialization for each set of type arguments. It reports unsupported operations when checking that specialization. Use a method for operations on `Stack<T>` where a generic function parameter cannot express that type.

A generic struct cannot be declared inside a generic function or another generic struct. A generic function or struct cannot use itself with a type that grows every time, such as `deep([x])` inside `deep<T>(T: x)`. The compiler stops after 64 nested copies.

### Numeric conversions

An integer converts implicitly only when all values fit. For example, `u8` widens to `u16`, `i16` or `i32`. An `i8` widens to `i64`. A signed value never becomes unsigned implicitly, and mixing `i32` with `u32` in one expression is an error, so write `->u32`. An explicit integer cast keeps the low bits. For example, `300->u8` is 44 and `(-1)->u8` is 255. The result has the new type wherever it goes next, so for a `u16` with the value 65535 `(w->i16)->i32` is -1. Casts in a row need parentheses. Only numbers, `char` and enum values can be cast to a number. A cast to `i1` asks "is it not zero" instead, so `2->i1` is `true`. A float that does not fit the target integer type panics. An unsigned literal is at most the `i64` maximum. Build larger `u64` values with an expression, such as `bnot 0->u64`.

An expression made only of integer literals is computed by the compiler. When the type is given, the result and every step must fit it. For example, `u8 x = 255 + 1` and `u32 x = 5 - 10` are errors. With `^=` the type is the smallest signed one that holds the result, so `x ^= 1` is `i1`, `x ^= 1 + 1` is `i8` and `x ^= 100 * 100` is `i16`. Comparing an unsigned value with a negative literal is an error too, because the answer would never change.

### Values and references

Numbers are copied. Arrays, maps and ordinary structs are passed by reference. Use `copy(x)` when you need a separate shallow copy. In `@pure` functions, copies that still share nested mutable objects with an argument are rejected. Returning or wrapping borrowed mutable objects is also rejected. This check is conservative. Objects live on a garbage-collected heap, and a reference is never null.

```ms
[i32]main()
|   array<i32> scores = [10, 20, 30]
|   scores[0] = 5
|   for score in scores
|   |   echo("score: " + score)
|
|   map<string, i32> ports = {"ssh": 22}
|   ports["http"] = 80
|   if has(ports, "ssh")
|   |   del(ports, "ssh")
|   for name in ports                // keys come in insertion order
|   |   echo(name + " = " + ports[name])
|
|   return len(scores) + len(ports)
```

Map keys are integers or strings. Updating a value keeps its position in the map. Adding or deleting keys during iteration can panic. Check for a key with `has` or work on a snapshot from `maps.keys`.

### Diagnostics

An invalid index, absent map key, integer division by zero or out-of-range float-to-integer cast raises a [catchable panic](#errors-without-crashes). An uncaught panic prints a diagnostic and exits with code 101.

```text
Runtime Error: index 3 out of bounds (len 3) at line 5
```

When the error happens inside an imported module, including the standard library (`mono.*`), the line is the one in your main file that called it, not a line inside the module. Compile errors in a module name its file and the line in it.

Compile errors show the file, line and column, the line of code with the exact place underlined, and a hint when there is one.

```text
error: Variable not found: cuont
  --> app.ms:4:12
  │
4 │ |   return cuont + 1
  │            ^^^^^
  = hint: did you mean 'count'?
```

At runtime, integer addition, subtraction and multiplication wrap on overflow. Adding 1 to an `i32` variable holding 2147483647 produces -2147483648. A literal-only expression with an explicit target type is checked at compile time. Dividing the minimum signed value by `-1` panics. Use [checked arithmetic](#math) to handle overflow as a result.

### Typing

Use `typeof(value)` to inspect the type as a string and `cstr(value)` to convert a printable value to text.

| Form | Example |
| --- | --- |
| Explicit type | `i32 count = 0` |
| Inferred type | `name ^= "value"` |
| Constant | `const i32 limit = 10`, `final limit ^= 10` |
| Assigned once, later | `final i32 limit`, then `limit = 10` on every path before it is read |
| Cast | `value->i8` |

Global variables are created from top to bottom, before `main`. The value of a global can use only globals declared above it, also through the functions it calls. Otherwise the program does not compile:

```ms
i32 first = second()                 // error: 'numbers' is used before it is created
array<i32> numbers = [1, 2]

[i32]second()
|   return numbers[1]
```

Move `numbers` above `first` to fix it.

A constant reference protects the object's fields, elements and nested objects. The compiler rejects writes through that reference and attempts to create mutable aliases by assignment, return or a call to an impure function. Iterating over a constant collection yields constant elements. Use `copy` for a mutable outer object.

```ms
use
|> mono.core.arrays

const array<string> NAMES = ["ann", "bob"]

[i32]total(array<string>: names) @pure
|   return len(names)

[i32]main()
|   echo(cstr(total(NAMES)))            // @pure functions take constants
|   echo(cstr(arrays.contains(NAMES, "bob")))
|   array<string> mine = copy(NAMES)    // push(NAMES, "x") and mine = NAMES are errors
|   push(mine, "eve")
|   return 0
```

`copy` detaches only the outer object, so for an array of arrays copy the inner ones too. A local constant made from an existing variable still sees changes made through that variable (`const array<i32> a = b`, then `push(b, 2)`). Write `= copy(b)` if it should not. A global constant always gets its own copy. A lambda that captures a constant sees a constant. `spawn`, `send` and `wait` copy by themselves.

## Syntax

### Multi-line strings

Each line of a multi-line string starts with `\\`. Everything after `\\` up to the end of the line is taken as is, without escapes, so quotes and backslashes need nothing special. Lines that follow each other are joined with a newline. There is no newline after the last one.

```ms
use mono.json

[i32]main()
|   string query =
|   |   \\SELECT name FROM users
|   |   \\WHERE name != "root" AND path LIKE 'C:\\%'
|
|   string help = \\usage: app [options]
|   |   \\  -v    verbose
|
|   echo(json.stringify(json.parse(
|   |   \\{"port": 8080}
|   )? else json.nullValue()))
|   return 0
```

The first line can follow `=` on the statement line, or start on the next line one level deeper. All further lines use that same indent, and each must be the very next line of the file. An empty line or a comment ends the string. A line with `)`, `,` or `]` one level shallower continues the expression after the string. Because a `\\` line runs to the end of the line, `f(\\text)` takes `text)` as the text. Close the call on the next line.

### Functions

Put the return type in square brackets and the parameter type before its name.

```ms
[i32]sum(i32: a, i32: b)
|   return a + b

[i32]main()
|   echo("1 + 2 = " + sum(1, 2))
|   return 0
```

### Function contracts

Put `requires` and then `ensures` at the start of a named function or method, before executable statements. A free function cannot be named `requires` or `ensures`. A method can. Each clause is an `i1` expression. The same syntax works in generic functions.

```ms
[void]append<T>(array<T>: a, T: x)
|   requires len(a) < 2147483647
|   ensures len(a) == old(len(a)) + 1
|   push(a, x)

[i32]clamp(i32: x, i32: lo, i32: hi) @pure
|   requires lo <= hi
|   ensures result >= lo and result <= hi
|   if x < lo: return lo
|   if x > hi: return hi
|   return x
```

1. Preconditions run in declaration order on entry. A false clause raises a catchable panic such as `requires failed in clamp`.
2. After all preconditions pass, each `old(expr)` in the postconditions is evaluated once, even if a later short circuit would skip it. The snapshot must be an integer, boolean, character or floating-point value. Use `old(len(a))` for the original size of an array.
3. Postconditions run on normal exit, after all `finally` blocks. They see the final parameter values. In a non-void function `result` denotes the actual return value, including an error returned through `?`. A local named `result` in the body is independent. An escaping panic skips postconditions. Failed checks do not roll back writes.

Contracts use the purity rules of `@pure` even in impure functions. They cannot propagate errors with postfix `?` or call a function parameter. A panic during evaluation propagates normally. Contract checks are active in JIT and native builds.

#### Optional MONOSAFE analysis

MONOSAFE uses Z3 to check contracts and selected operations before execution. With a [MONOSAFE build](monosafe/README.md#build-and-test), run these commands from the repository root.

```bash
ms --verify examples/04-contracts/proven.ms
ms --verify-strict --verbose examples/04-contracts/proven.ms
ms --verify --timings run examples/04-contracts/proven.ms
```

`--verify` rejects definite violations. `--verify-strict` also rejects possible violations and unresolved checks. Both modes retain runtime checks. The totals count individual checks on modeled paths. See [analysis coverage and limits](monosafe/README.md#how-it-works) and the [contract walkthrough](examples/04-contracts/README.md).

### Operators

| Operator | Meaning |
| --- | --- |
| `=` | Assignment |
| `+=`, `-=` | Update a value in place |
| `^=` | Declaration with inferred type |
| `+ - * / %` | Arithmetic, `+` also joins strings |
| `**` | Power, binds tighter than `*` and from the right. For example, `2 ** 3 ** 2` is `2 ** 9`. Integer power with a negative exponent panics |
| `band bor xor shl shr bnot` | Bitwise operations on integers, written as words because `\|` marks indentation. They bind tighter than comparison. For example, `x band 1 == 0` is `(x band 1) == 0`. `shr` keeps the sign of a signed value and fills an unsigned one with zeros. Shifting by a negative amount or by the type's width or more panics |
| `== != > < >= <=` | Comparison of numbers and strings |
| `and or !` | Logical operations |
| `->` | Cast |
| `\|>` | Pipe the input into a call or expression |
| `\|!>` | Run a stage for its effects and pass the original input on |

### Pipes

The pipe and tap operators group from the left and bind more loosely than `or`. For example, `2 + 3 |> _ * _` yields 25. A pipe may continue on the next line, which starts with `|>` and is indented at least as much as the statement it continues. Use parentheses to compare the output of a call, as in `(text |> len) > 0`.

Without a placeholder, a function name, lambda or `func` value receives the input as its first argument. A call keeps its written arguments after the input.

```ms
[i32]add(i32: a, i32: b)
|   return a + b

[i32]twice(i32: x)
|   return x * 2

[i32]main()
|   echo(cstr(3 |> add(4)))          // add(3, 4)
|   echo(cstr(5 |> twice |> add(1))) // add(twice(5), 1)
|   return 0
```

Use `_` anywhere in the stage expression to choose where the input goes. This disables automatic argument insertion for that stage. The input is evaluated once before the stage, even when it appears several times. In `3 |> _ + (4 |> _ * _)` the inner placeholders refer to 4 and the outer one to 3. A lambda starts a separate scope. Use its named parameters inside the body.

```ms
use mono.core.strings, mono.core.parse

[i32]main()
|   string text = StringBuilder()
|   |   |!> .append(" 42 ")
|   |   |> .build()
|   |   |> strings.trim
|   |   |!> echo()
|   i32 port = text |> parse.int32? else 80 |> _ + 1
|   echo(cstr(port))
|   return 0
```

A leading `.method(args)` means `_.method(args)`. A tap (`|!>`) keeps the input, including mutations to the same object. It accepts a void call or discards an ordinary return value. A tap cannot silently discard a `result<T>`. Handle it explicitly, for example with `text |!> parse.int32()?` in a function returning a result.

Postfix `?` unwraps the stage output. The next pipe runs after either the successful value or the fallback in `? else`. Parenthesize a pipeline intended only for the fallback. A plain `|>` does not unwrap results automatically. A new line starting with either operator continues the expression.

Code can be nested up to 256 levels (brackets, blocks and types together), and one expression can chain up to 1000 operations. An `else if` chain has the same limit of 1000. Deeper code is a compile error.

### Control structures

- `if`, `else if`, `else`
- [`match`](#match) on an enum or a `result<T>`
- `for i in range(n)` visits 0 through `n - 1`. `range(a, b)` excludes `b`.
- `for x in array` visits elements, `for key in map` visits keys in insertion order and `for c in text` visits bytes. A [channel loop](#tasks) waits for values until the channel closes and drains.
- `while ...`
- `break`, `continue`

A single simple statement can follow `:` on the same line. After an inline branch, `else` and `else if` can continue on the same line or start their own. Inline and indented branches can be mixed.

```ms
[i32]sign(i32: n)
|   if n < 0: return -1
|   else if n == 0: return 0
|   else: return 1

[i32]abs(i32: i)
|   if i < 0: return i * (-1) else: return i
```

An inline branch contains exactly one statement. Nested control blocks use the indented form.

Code after `return`, `break`, `continue` or `panic` in the same block never runs. The compiler warns about it, and the program still builds. A `return` that ends the function after `panic` is fine, and so is code after an exit that exists for one platform only (`comptime if`).

### Labels

Place labels after the function signature.

| Label | Effect |
| --- | --- |
| `@entry` | Marks the entry point instead of `main` |
| `@strict` | No implicit casts or type inference. Declare nonempty effects |
| `@effects(...)` | Upper bound on the effects of a function |
| `@pure` | No side effects, checked by the compiler |
| `@private` | Restrict a function, method or field to its declaring module |
| `@overwrite` | Replaces an imported function on purpose |
| `@test` | A unit test, run only by `ms test`, see [Testing](#testing) |

A function marked `@pure` can take `func` parameters. The caller must pass a function marked `@pure` or a lambda. Inside it, a lambda is `@pure` too, and a local `func` can hold only a lambda, a `func` parameter or a function marked `@pure`. A `func` from a struct field, array or map cannot be called there, since nothing says it has no side effects. A pure function and a contract can read a global constant of a scalar type, an enum or a `string`. Mutable globals and constant arrays, maps and structs stay hidden there.

### Effects

The compiler infers effects on resolved calls. An explicit declaration sets an upper bound. Callers see that bound even when the current implementation uses a subset. Without a label, callers see the inferred set. Recursive calls and mutually recursive calls are solved together until the sets stop growing.

```ms
use mono.core.fs

[result<string>]loadConfig(string: path) @effects(fs.read)
|   return fs.readFile(path)

[void]apply(func<string, void>: action, string: text) @effects(action)
|   action(text)

[void]show(string: text) @effects(io.stdout)
|   echo(text)

[i32]main() @effects(io.stdout)
|   apply(show, "ready")
|   return 0
```

- `@effects()` requires an empty set. `@pure` also enforces ownership and aliasing rules. A user-declared `@pure` extern contributes `ffi`. Its enclosing `unsafe` block contributes `mem.unsafe`.
- `@effects(fs.*)` expands to the current filesystem effects. Unknown and duplicate names are errors.
- A callback name in the list stands for the effects of the argument at that call site. This also works through forwarding functions and lambdas that capture the callback. To restrict a parameter, write `@pure func<i32, i32>: f` or `@effects(io.stdout) func<void>: f`. A bounded callback contributes its upper bound when called.
- For an indexed call through a map or array of functions, the compiler combines the effects of the possible targets across all keys. It tracks literals, indexed writes, aliases, factory returns and struct fields. A collection supplied by an unknown caller or containing an unresolved callback still contributes `unknown`. Reassignment of function values is conservative. An unresolved effect does not fit a declaration unless it lists `unknown`.
- `@strict` requires a declaration for effectful functions. A missing or exceeded bound gives E0421 with a call path. E0422 identifies an incompatible callback.

| Operation | Effects |
| --- | --- |
| Files | `fs.read`, `fs.write`, `fs.delete` |
| Sockets | `net.read`, `net.write`, `net.listen`, `net.connect` |
| Process and environment | `proc.spawn`, `proc.kill`, `env.read`, `env.write` |
| Clock and randomness | `time.read`, `random` |
| Standard streams | `io.stdin`, `io.stdout`, `io.stderr` |
| Native operations | `mem.unsafe`, `ffi` |
| Shared state | `state.read` for mutable globals, `state.mutate` for external writes including borrowed objects |
| Concurrency | `thread.spawn`, `sync` |
| Anything at all | `unknown` means the compiler cannot tell what the call does |

### Effects at native boundaries

- **Standard library.** The compiler trusts declarations under the installed `mono.*` standard library. For example, `time.current` contributes `time.read`.
- **User externs.** The compiler adds `ffi`, any declared effects and known effects of recognized symbols. It also adds `unknown` unless the declaration promises `@pure`. The surrounding `unsafe` block adds `mem.unsafe`.
- **D runtime.** A function in `mono.toml` with no `pure = true` flag and no entry in [Effects.cpp](src/visitors/Effects.cpp) contributes `unknown`.
- **[Plugins](#plugins).** A call with an array contributes `state.mutate`. Other calls contribute no effects.

Trust covers effects only. It does not make the standard library proven.

The analysis includes both sides of branches, instantiated templates, struct defaults and global initializers at entry. It grants no permissions.

```bash
ms --effects app.ms
ms --effects-strict app.ms
ms --effects-json app.ms
ms --fix-effects app.ms
ms --verify --verbose app.ms
```

Normal compilation infers silently. `--effects` prints summaries and warns about missing declarations. `--effects-strict` requires them throughout the input file. `--effects-json` reports the function, source line, declared effects (`null` if absent) and inferred effects. Add `--verbose` to include imports. `--fix-effects` adds missing declarations in the input file, preserves explicit bounds and skips unresolved calls. MONOSAFE shows effect summaries for active functions with `--verify --verbose`.

### Generic functions

A function can work with any type. The types are worked out from the arguments, and the compiler checks and generates a separate copy for each set of types.

```ms
[T]first<T>(array<T>: items)
|   return items[0]

[array<T>]pair<T>(T: a, T: b)
|   return [a, b]

[i32]main()
|   echo(first(["a", "b"]))     // T is string
|   echo("" + first([1, 2]))    // T is i32
|   array<f64> p = pair(0.5, 1.5)
|   return 0
```

### Passing functions

A function can be passed by name to a parameter of type `func`. Together with generic functions this is enough to write `filter`, `map` or `sort` in the language itself.

```ms
[array<T>]filter<T>(array<T>: items, func: keep(T: x) -> i1)
|   array<T> out = []
|   for x in items
|   |   if keep(x)
|   |   |   push(out, x)
|   return out

[i1]isEven(i32: x)
|   return x % 2 == 0

[i32]main()
|   array<i32> even = filter([1, 2, 3, 4], isEven)
|   return len(even)
```

Pass a named function directly when the parameter specifies its signature. Wrap an overloaded function in a lambda to choose an overload. In `func<i32, i32>` the last type is the return type and the preceding types are arguments. `func<void>` takes no arguments and returns nothing.

Pipes call the same functions without nesting, as in `xs |> arrays.filter(isEven) |> arrays.mapped(twice)`.

### Array length and capacity

```ms
use
|> mono.core.arrays

[i32]main()
|   array<i32> a = make<i32>(3, 8)
|   arrays.fill(a, 42)
|   reserve(a, 100)
|   resize(a, 1)
|   resize(a, 3)
|   echo(cstr(a[0]))        // 42
|   echo(cstr(a[1]))        // 0
|   echo(cstr(len(a)))      // 3
|   echo(cstr(capacity(a))) // at least 100
|   return 0
```

`push(a, x)` appends an element. `pop(a)` removes and returns the last element and panics on an empty array. Sizes count elements and use `i32`. Only indices below `len(a)` and at least zero are valid.

- `make<T>(length)` creates a new array with capacity equal to its length. An optional second argument sets its exact initial capacity. Negative lengths and capacities below the length panic.
- `capacity(a)` returns how many elements the buffer can hold before it has to grow.
- `reserve(a, n)` ensures room for at least `n` elements without changing length or reducing capacity.
- `resize(a, n)` preserves the first `min(len(a), n)` elements. Shrinking releases discarded references and keeps capacity. Growing initializes new elements, including previously discarded slots.
- `reserve` and `resize` mutate the same array for all aliases. Both panic on a negative size. Neither requires an import.
- `arrays.fill(a, value)` from `mono.core.arrays` assigns the same value to every existing element. For objects this shares one reference.

`make` and `resize` require a default element value. Numbers and chars start at zero, booleans at false and strings at `""`. Each nested array or map starts empty and independent. Each struct is constructed separately, calling its zero-argument `init` if present. Structs with only parameterized constructors and types such as `result<T>` have no default here. Use an empty array, `reserve` and `push` for those types. If a constructor panics during growth, the elements already initialized remain in the array.

### Copying array elements

```ms
[i32]main()
|   array<i32> a = [1, 2, 3, 4, 5]
|   copyInto(a, 1, a, 0, 4)  // [1, 1, 2, 3, 4]
|   array<i32> b = make<i32>(6)
|   copyInto(b, 1, a)        // [0, 1, 1, 2, 3, 4]
|   return 0
```

`copyInto(dst, dstOffset, src, srcOffset, count)` copies `count` elements between arrays of the same element type. A `string` source is also accepted when `dst` is an `array<char>`. Offsets and count are then in bytes. The three-argument form copies the entire source. Arguments are evaluated once, from left to right. Overlapping ranges work in either direction. Object references are shared. The operation returns `void` and leaves length and capacity unchanged.

Offsets and count are non-negative `i32` values measured in elements. Both ranges must fit within the current lengths. A zero-length copy allows an offset exactly at the end. An invalid range panics before any elements are copied. The destination must be writable. In a function marked `@pure`, copying from a borrowed array is allowed only when the copied elements cannot expose mutable references.

### Lambdas

A lambda is written like a function header without a name, with `->` and an expression or `:` and a block.

```ms
use mono.core.arrays

[i32]main()
|   i32 k = 10
|   array<i32> big = arrays.filter([1, 20, 30], [i1](i32: x) -> x > k)
|   func<i32, i32> twice = [i32](i32: x) -> x * 2
|   f ^= [i32](i32: x):
|   |   echo("got " + x)
|   |   return x + 1
|   return twice(f(1))
```

A lambda captures the local variables its text mentions by value, at the moment it is created. Changing `k` later does not change the lambda. A `final` that has no value yet cannot be read inside the lambda. A captured variable cannot be assigned inside the lambda, but the object it refers to can change, so `push(log, x)` on a captured array works. A lambda can be kept in a local variable declared as `func<...>` or with `^=`.

A lambda with a block can be written inside a call. The block ends where the call continues, on a line that starts with `)` or `,` at the call's indentation.

```ms
use mono.core.arrays

[void]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> tens = arrays.mapped(a, [i32](i32: v):
|   |   i32 r = v * 10
|   |   return r
|   )
|   echo(cstr(tens[2]))     // 30
```

Functions and lambdas can also be stored in arrays, maps and struct fields, for example a table of handlers, and called directly as `table["k"](3)`, `list[0](x)`, `h.run(4)`. A global variable cannot hold a function.

```ms
[struct]Button
|   string label = "ok"
|   func<i32, i32> onClick = [i32](i32: x) -> x + 1   // a field default captures nothing

[i32]main()
|   map<string, func<i32, i32>> commands = {}
|   commands["double"] = [i32](i32: x) -> x * 2
|   echo(cstr(commands["double"](21)))                // 42
|   Button b = Button()
|   echo(cstr(b.onClick(1)))                          // 2
|   return 0
```

### Overloading

Functions with the same name and different parameters are separate functions. A call picks the one whose parameters fit the arguments best. It prefers an exact type, then the nearest lossless widening, then an integer to a float. An integer literal fits `i32` best and a decimal literal fits `f64`. A literal never picks a type it does not fit while another overload accepts it. A literal with a cast, such as `1->u64`, has exactly that type. Two equally good candidates make the call ambiguous. Add `->` to choose. An overloaded function cannot be passed by name. Wrap the one you need in a lambda. Generic functions and `main` cannot be overloaded. Overloads work the same across modules. An imported `show` picks among all of the module's `show` functions, also under an alias.

```ms
[string]show(i32: x)
|   return "int " + x

[string]show(string: s)
|   return "str " + s

[i32]main()
|   echo(show(5))       // int 5
|   echo(show("a"))     // str a
|   return 0
```

## Errors without crashes

Something that can fail returns `result<T>`. The caller checks it, and the program keeps running.

```ms
[result<i32>]parseDigit(string: s)
|   if len(s) != 1
|   |   return err(1, "expected one digit")
|   char c = s[0]
|   if c < '0' or c > '9'
|   |   return err(2, "not a digit: " + s)
|   return ok(c->i32 - '0'->i32)

[i32]main()
|   result<i32> r = parseDigit("x")
|   if ?r                        // the same as r.ok
|   |   echo("digit " + r.value)
|   else
|   |   echo("error " + r.code + ": " + r.error)
|   return 0
```

Postfix `r?` unwraps a successful result. Without a local handler, an error immediately returns the original error code and message from the enclosing function, which must return `result<U>`. `U` may differ from the unwrapped type. Prefix `?r` remains a boolean success check. The operand is evaluated once. Postfix `?` binds before arithmetic and works with `result<void>` as a standalone statement.

```ms
use
|> mono.core.parse

[result<i32>]sumNumbers(string: a, string: b)
|   i32 x = parse.int32(a)?
|   i32 y = parse.int32(b)?
|   return ok(x + y)
```

Use `r?->i64` for a cast after unwrapping. A nested result can be unwrapped with `r??`. A field, a method or an index can follow directly: `load()?.name`, `load()?.items[0]`. Mutable values borrowed from arguments remain subject to `@pure` checks.

`parse.int32(s)` returns `result<i32>`. It accepts decimal digits with an optional leading `+` or `-`. Empty input, whitespace, trailing characters and values outside the `i32` range return errors (code 1 for syntax, 2 for range). Check `.ok` before reading `.value`.

Reading `r.value` from an error raises a runtime panic with the original message. It exits with code 101 if no panic handler catches it. The compiler rejects unused results, including a local binding such as `r ^= save()` if no later expression reads `r`. Write `_ ^= save()` to ignore one on purpose. Use `result<void>` and `return ok()` when there is no value. A native function in D returns the same layout with `resultOk`, `resultErr`, `resultVoidOk` and `resultVoidErr` from `mono/std/core/abi.d`.

[`match`](#match) handles both outcomes and binds the value or the error. Local handling also works in ordinary functions such as `[i32]main()`.

```ms
use
|> mono.core.parse

[i32]main()
|   port ^= parse.int32("invalid")? else 8080
|   n ^= parse.int32("42")? else: echo(error.error); return error.code
|
|   attempt
|   |   value ^= parse.int32("7")?
|   |   array<i32> rows = [value]
|   |   echo("" + rows[9])
|   else error
|   |   echo(error.error)
|   panic info
|   |   echo(info.message + " at line " + info.line)
|   finally
|   |   echo("done")
|   return 0
```

`? else expression` evaluates the result once and evaluates the replacement only on error. The replacement must fit the unwrapped type. Use parentheses to delimit it inside a larger expression. `result<void>` has no replacement value. `? else: statements` binds the original error as `error` (`result<void>`, read-only `.ok`, `.code`, `.error`) and must end in `return`, `break` or `continue`. Semicolons separate statements in this inline handler. Its binding is scoped to the handler. The action form consumes the remainder of the line and should be used as the final expression of a statement.

Within an `attempt`, bare `?` sends an error to the nearest enclosing `else name` handler in the **same function**. Called functions still propagate their results through their own return values. An `attempt` needs at least one of `else name`, `panic name` or `finally`. Each can appear once. A failure inside a handler targets an outer handler. Each block has its own scope. Declare resources before `attempt` to use them in `finally`.

`finally` comes last and takes no binding. It runs once after the body and any selected handler, including on `return`, `break`, `continue`, a propagated `?` error or a controlled panic. Nested blocks clean up from the inside out. A loop entirely inside the body can break or continue without leaving the attempt.

The return expression is evaluated before cleanup. When cleanup finishes normally, the pending exit resumes. **A new exit from `finally` replaces the pending one**, so a `return` there can suppress a panic. Errors and panics escaping cleanup go to the enclosing scope.

`panic info` catches controlled runtime failures, including those in deeper calls. These include integer division by zero/overflow, invalid numeric casts, array/string bounds, empty `pop`, missing map keys, map mutation during iteration, stack overflow, erroneous `.value` access, and checked standard-library string operations. It binds an immutable `panic_info` snapshot with `.message` and `.line` (0 if unknown). `? else` handles returned result errors only. A panic while evaluating the operand or replacement still goes to a surrounding panic handler. Side effects are not rolled back. OOM and arbitrary native crashes remain fatal. Fatal failures bypass `finally`. Closing files and releasing locks require explicit cleanup.

### Native runtime ABI

The compiler passes an explicit hidden `MsPanicContext*` through language calls, including methods, constructors and `func<>` calls. Ordinary values keep their existing layouts. After a failed call, the compiler checks the channel before using its return value. Each program invocation owns its context. There is no global error flag. Language function symbols are internal to the compiled module, so their private calling convention cannot override C runtime functions with the same name.

Native functions opt in with `panic_context = true` in `mono.toml` and accept a final `MsPanicContext*` argument, in addition to their declared language arguments. They report a controlled failure with `ms_raise(message, line, context)` and **return immediately**. They must also propagate failures from their own helpers before using any placeholder return value. `ms_raise` copies the message into a language string. A native function without this contract remains an ordinary C call. Calling `ms_panic` still exits. Rebuild executables and native libraries after this calling-convention change. An old binary is not compatible with the updated checked standard-library entry points.

Native string returns must use `newString(length)`, `stringFromBytes(data, length)` or `stringFromCString(text)` from the same ABI module. Strings still pass a C-compatible data pointer, but now carry a `u64` byte length immediately before it. Do not return raw C/D literals or `malloc` buffers as language strings. `resultErr` copies native error messages into this format. Rebuild native extensions and executables against the updated runtime.

## Native integration

### C FFI

An `[extern]` block declares a namespace of C symbols. The quoted name selects a library. Declarations have no body. Native calls require an `unsafe` block. They use the C calling convention without the MONOSCRIPT panic argument.

```ms
comptime if target.os == "linux"
|   [extern]libc("c")
|   |   [usize]strlen(cstr: text)
comptime if target.os == "windows"
|   [extern]libc("ucrtbase")
|   |   [usize]strlen(cstr: text)

[i32]main()
|   unsafe
|   |   echo(cstr(libc.strlen("hello")))
|   return 0
```

An extern declaration may end with `@pure`. The author promises that the C function has no side effects and touches only memory reachable from its arguments. The compiler cannot verify this promise. A function marked `@pure` may contain `unsafe` blocks. Inside them it can call only `@pure` extern functions, `store` and `callback` are rejected, and `data`/`addr` cannot point into an array or record the function was given. Only its own local storage can be written.

```ms
[extern]c("c")
|   [ptr<char>]strchr(cstr: text, i32: ch) @pure

[i32]find(string: text, char: ch) @pure
|   unsafe
|   |   ptr<char> hit = c.strchr(text, ch->i32)
|   |   if ptrNull(hit): return -1
|   |   return (hit - data(text))->i32
```

`comptime if target.os == "linux"` and `comptime if target.os != "windows"` select indented source lines before parsing and resolving imports. An unknown platform name is an error. Use separate conditions for each branch. The target is the host running the compiler unless `--target linux` or `--target windows` is given. For now `--target` with another OS only checks the program, so the branches for every platform can be type-checked on one machine. Running and building still need that OS. In the test suite, `// target: windows` does the same for a test.

JIT and REPL load `libNAME.so` on Linux (with special handling for libc and libm) or `NAME.dll` on Windows. Native builds add `-lNAME` to the linker command, so the corresponding development or import library must be available. Use plain library names and exact symbol names. JIT and REPL take each function only from the library named in its block, and report an error if it is not there. All libraries share one symbol namespace: declaring one name from two libraries, with two different C signatures, or with the name of a runtime function such as `substr` or `count` is an error. In a native build the system linker picks the library, as for any C program, so avoid names that the C library also exports.

Use fixed signatures with `i8` through `i64`, `u8` through `u64`, `char`, `float`, `f64`, `ptr<T>` or a `void` return. `usize` and `isize` are unsigned and signed integers the size of a host pointer. A `cstr` parameter borrows the NUL-terminated bytes of a MONOSCRIPT string for the call. The callee must neither modify nor retain it. Use a pointer for C string returns. Variadic functions and records passed by value are unsupported.

```ms
[struct]Header @repr(C)
|   u32 size
|   u8 tag[4]

[i32]main()
|   Header h = Header()
|   h.tag[0] = 65
|   unsafe
|   |   ptr<u32> field = addr(h.size)
|   |   store(field, 42)
|   |   echo(cstr(load(field)))
|   echo(cstr(sizeof(Header)))
|   return 0
```

C records are zero-initialized and use the target's natural layout. Fields can be C scalars, pointers or fixed arrays of those types. Indexing a fixed array checks its bounds. Pass the record address with `addr(h)`, or the first element with `addr(h.tag[0])`. `sizeof(T)` and `alignof(T)` return byte counts and work outside `unsafe`.

| Inside unsafe | Meaning |
| --- | --- |
| `addr(x)` | Address of writable storage or a C record |
| `data(array)` | Pointer to the array's element storage |
| `data(string)` | Borrow a `ptr<char>` to the first byte, including the NUL terminator for an empty string. Keep the string alive and never write through this pointer. |
| `p - q` | Signed distance in elements (`isize`) between matching `ptr<T>` values. Use pointers into the same buffer, including one past the end. `T` must be a C scalar or a `@repr(C)` record. |
| `ptrAdd(p, i)` | Advance by a signed i32 element count |
| `ptrNull(p)` | Check a raw pointer for null |
| `load(p)`, `store(p, x)` | Read or write one value, copying a C record by value |
| `callback(f)` | C entry pointer for a named, noncapturing function with a compatible scalar signature |

Only raw pointers can be initialized with `null`. Any typed pointer can be passed to `ptr<void>`. Dereferencing null with `load` or `store` panics. The compiler does not check other addresses, allocation sizes, pointer lifetimes or C declarations against headers. Keep owners alive, avoid resizing arrays while their data is borrowed and never return an address of a local. Callbacks are intended for synchronous calls on the calling thread. Their signatures must match the native API. A panic escaping a callback terminates the process.

For example, on Linux, `qsort` can call a MONOSCRIPT comparison function.

```ms
[extern]libc("c")
|   [void]qsort(ptr<void>: base, usize: count, usize: size, ptr<void>: compare)

[i32]compare(ptr<i32>: a, ptr<i32>: b)
|   unsafe
|   |   if load(a) < load(b): return -1
|   |   if load(a) > load(b): return 1
|   return 0

[i32]main()
|   array<i32> numbers = [3, 1, 2]
|   unsafe
|   |   libc.qsort(data(numbers), len(numbers)->usize, sizeof(i32), callback(compare))
|   echo(cstr(numbers[0]))
|   return 0
```

### Plugins

A library name ending in `.wasm` selects MonoVM. The guest runs with separate memory and restricted imports. Its calls need no `unsafe` block. They can still fail.

The declaration repeats the C signatures: the same function names, the same parameters in the same order, the same return type wrapped in `result<T>`. The name of the block is only a namespace. The library itself needs no changes and no special header.

```c
// math.c
int sum(const unsigned char* data, int size) {
    int total = 0;
    for (int i = 0; i < size; i++) total += data[i];
    return total;
}
```

```ms
// math.ms
[extern]math("math.wasm")
|   [result<i32>]sum(array<u8>: data, i32: size)
```

Build `math.wasm` with `ms plugin build math.ms math.c`. The builder uses [Zig](https://ziglang.org/download/) from `PATH` or the `ZIG` environment variable. Place `main.ms` in the same directory and run `ms run main.ms`. Both the JIT and native compiler embed the module bytes.

```ms
// main.ms
use math

[i32]main()
|   array<u8> data = [97, 98, 99]
|   total ^= math.sum(data, len(data))? else: eecho(error.error); return 1
|   echo("sum " + total)
|   return 0
```

- **Parameters** can be integers from 8 through 64 bits, `float`, `f64`, `string` and arrays of these numbers. An array becomes a plain pointer. If the function needs a length, pass it yourself.
- **Arrays are copied in and back.** After a successful call the array holds what the function left in it. After a failed call it is unchanged. The array cannot grow.
- **The return type** is `result<T>` with a number, `string` or `void`. A C function cannot return an array, because the length of a bare pointer is unknown. Pass an array for it to fill.
- **Errors** mean the plugin crashed, exceeded a limit or returned `NULL` instead of a string. `code` is then `-1`. A status such as `return 1` is an ordinary value, and your program checks it.
- **Purity.** A plugin without array parameters is `@pure`. With an array it contributes `state.mutate`, so it cannot take a constant array.
- **Every call starts with fresh memory.** A plugin keeps nothing between calls, so there is nothing to free.
- **Host services** are restricted. The wrapper discards supported standard output calls. A module with unresolved host imports fails to load.

Validate guest output before using it. Running plugins currently requires Linux and an [ms build with Wasmtime](monovm/README.md#requirements).

## Tasks

`spawn(f)` runs a function without parameters in a new OS thread and returns a `task<T>` right away. `wait(t)` blocks until the task ends and returns a `result<T>` containing either the value or `err` with the panic message if the task panicked. A panic in a task never stops the program, and a task can be waited on any number of times.

```ms
[i64]work(i64: n)
|   i64 s = 0
|   for i in range(n)
|   |   s = s + i
|   return s

[i32]main()
|   task<i64> a = spawn([i64]() -> work(1000))   // the lambda captures its arguments when spawn runs
|   b ^= spawn([i64]() -> work(10))
|   echo(cstr(wait(a)? else -1) + " " + cstr(wait(b)? else -1))
|   return 0
```

The first `spawn` enables Boehm’s per-thread allocation lists. When `main` returns, the process stops all unfinished tasks. Use `wait` before returning if a task must finish.

A channel `chan<T>` passes values between tasks. `chan(n)` creates one with room for `n` values. Like `ok()`, it takes its type from where it is stored, so declare the variable as `chan<T>`. `send(c, x)` waits while the channel is full, `recv(c)` waits for a value, and `close(c)` says no more values will come. `for x in c` reads until the channel is closed and empty.

```ms
[void]worker(chan<string>: jobs, chan<i32>: done)
|   i32 n = 0
|   for job in jobs                 // ends after close(jobs) and the last value
|   |   n = n + len(job)
|   send(done, n)

[i32]main()
|   chan<string> jobs = chan(4)
|   chan<i32> done = chan(1)
|   w ^= spawn([void]() -> worker(jobs, done))
|   send(jobs, "ab")
|   close(jobs)
|   echo(cstr(recv(done)))          // 2
|   _ ^= wait(w)
|   return 0
```

Values left in a closed channel can still be received. Sending to a closed channel, receiving from a closed empty one, closing twice and `chan(0)` are panics, which `attempt` can catch. If every task waits on a channel that nobody will use, the program hangs. There is no deadlock detection.

The compiler and runtime enforce these rules for data passed between tasks. External resources such as [socket handles](#networking) have separate sharing rules.

- **Copies at the boundary.** Everything captured by the function given to `spawn`, passed to `send` or taken with `wait` is copied recursively. This includes arrays, maps, structs, the value of a `result` and what a `func` captured. Every `wait` returns a new copy, so waiting in a loop for a large value costs a copy each time. Strings are immutable and shared as they are. Channels and tasks are shared on purpose.
- **Mutable globals in tasks.** Code a task runs, including every function it calls, cannot read or write a mutable global. Constants and enum values are fine. A global constant that holds a `func` is prohibited because threads would share its captures. The compiler names the global and the function that uses it.
- **A `func` that uses such a global cannot leave its thread.** When the compiler does not see which function the value holds, for example because it came as a parameter, `spawn`, `send` and `wait` can panic with a diagnostic such as `bump uses global variable 'total', it cannot be passed to another thread`.

```ms
[i32]grow(array<i32>: a)
|   push(a, 99)
|   return len(a)

[i32]main()
|   array<i32> a = [1, 2]
|   t ^= spawn([i32]() -> grow(a))         // the task works on its own copy of a
|   echo(cstr(wait(t)? else -1))           // 3
|   echo(cstr(len(a)))                     // 2
|   return 0
```

Each object is copied once. A loop of references stays a loop, and two variables that point to one object still point to one copy.

## User-defined types

### Structs

Fields have a declared or inferred type. A method named `init` initializes a new instance. Use `self` to access the current instance. A field or method marked `@private` is visible throughout its declaring module. For example, `i32 count = 0 @private` allows functions in the same file to access the counter. Namespaces can define distinct structs with the same short name. See [Modules](#modules).

```ms
[struct]User
|   i32 age = 18
|   string name = "anon"

|   [void]birthday()
|   |   self.age = self.age + 1
|
|   [string]describe() @pure
|   |   return self.name + " is " + self.age

[i32]main()
|   User user = User()
|   user.birthday()
|   echo(user.describe())
|   return 0
```

`@private` is the only label accepted on a field. It can also follow a `late` field, as in `late string name @private`.

Inside a method, `self` is the object. A constant object can only call `@pure` methods (see [Typing](#typing)), and a `@pure` method cannot change `self`.

### Late fields and Option

A `late` field starts empty, even for a generic type parameter. The constructor reserves space for the field and a presence flag without constructing its value. Only struct fields can use `late`. They require an explicit type and cannot have an initializer.

```ms
[struct]Entry
|   late string name

[i32]main()
|   Entry entry = Entry()
|   entry.name = ""
|   if defined entry.name: echo("present")
|   unset entry.name
|   return 0
```

Assignment sets the flag even for zero, false or an empty string. `unset` clears the flag and releases the stored reference. Clearing an empty field is fine. Reading an empty field triggers a catchable panic. In `defined a.b.c` and `unset a.b.c`, only the last field skips the read check. Accessing an empty `a.b` still panics. The same mutation rules as field assignment apply to `unset`.

Import `mono.core.option` for a reusable `Option<T>`. Like other structs, an option is shared by reference. Use `copy` for an independent wrapper with a shallow copy of the value.

```ms
use mono.core.option

[struct]Node
|   i32 value = 0
|   Option<Node> left = Option()
|   Option<Node> right = Option()

[i32]main()
|   Option<i32> number = Option()
|   number.set(42)
|   if number.hasValue(): echo(cstr(number.unwrap()))
|   number.reset()
|   echo(cstr(number.unwrapOr(10)))
|   return 0
```

`unwrap()` panics on an empty option. `unwrapOr(fallback)` takes an ordinary argument, so the fallback is evaluated even when the option contains a value. Creating an empty `Option<Node>` does not construct a `Node`.

### Enums

```ms
[enum]Color
|   Red
|   Green
|   Blue = 10        // the next member is 11

[i32]main()
|   Color c = Color.Blue
|   if c == Color.Blue
|   |   echo(cstr(c))         // 10
|   return (1->Color)->i32    // 1
```

An enum is its own type stored as `i32`. Its values only support `==` and `!=`, cannot be assigned or mixed with numbers implicitly, and convert with `->` to and from integers. `cstr` prints the number.

Namespaces can contain enums, structs and functions. Declare enum members with decimal integer literals in the signed `i32` range or omit the value for automatic numbering. The next implicit value must also fit in `i32`. Inside the namespace it has its short name, outside only the full one.

```ms
[namespace]json
|   [enum]Kind
|   |   Null
|   |   Int
|
|   [i1]isNull(Kind: k) @pure
|   |   return k == Kind.Null

[i32]main()
|   json.Kind k = 1->json.Kind
|   echo(cstr(json.isNull(k)) + " " + cstr(k == json.Kind.Int))   // false true
|   return 0
```

Inside the namespace the short name wins over a global enum with the same name.

### Match

`match` picks a branch by the member of an enum or by the outcome of a `result<T>`. The compiler rejects a `match` that misses a case and names what is missing.

```ms
use mono.core.parse

[enum]Status
|   Running
|   Stopped
|   Failed

[string]describe(Status: status)
|   match status
|   |   Status.Running: return "running"
|   |   Status.Stopped: return "stopped"
|   |   Status.Failed:  return "failed"

[void]show(string: text)
|   match parse.int32(text)
|   |   ok(value): echo("" + value)
|   |   err(error): eecho(error.error)
```

A branch takes one simple statement after `:` or an indented block without `:`, like `if`. The value is evaluated once. When every branch returns, the function needs no `return` after the `match`.

- **Enums.** A branch names one member. A final `else` covers the rest. Without `else` every member needs a branch, so a new member shows up as an error in each such `match`. An explicit cast such as `7->Status` can produce a number that is not a member. It goes to `else`, and without `else` it panics.
- **Results.** The branches are `ok(name)` and `err(name)` in any order, or one of them and `else`. `name` is visible only in its branch. The error is a read-only `result<void>` with `.code` and `.error`. Write `ok(_)` or `err(_)` to ignore it on purpose, and `ok()` for `result<void>`.

`match` is a statement and does not produce a value. It does not accept numbers or strings. The word is not reserved: functions and variables can still be named `match`.

## Programs and modules

### Command-line arguments

`os.args()` from `mono.core.os` returns the arguments without the program name. Everything after the file in `ms run` belongs to the program, the same as for a built executable. Compiler flags go before the file.

```ms
use
|> mono.core.os

[i32]main()
|   for a in os.args()          // ./ms run app.ms first second   or   ./app first second
|   |   echo(a)
|   return 0
```

### Environment variables

`os.env(name)` returns `result<Option<string>>` and has the effect `env.read`. The [option](#late-fields-and-option) is empty if the variable is not set, and holds `""` if it is set to an empty string.

```ms
use
|> mono.core.os
|> mono.core.option

[i32]main()
|   Option<string> home = os.env("HOME")? else: eecho(error.error); return 1
|   if home.hasValue(): echo(home.unwrap())
|   else: echo("HOME is not set")
|   return 0
```

Error 1 means that the name is empty or contains `=`. Error 2 means that the value is not valid UTF-8. The messages never contain the value.

### Modules

Import a whole module or select functions by name. Use `:` to give an imported function a local alias. A local function that intentionally replaces an imported one needs `@overwrite`.

```ms
use
|> mono.core.parse
|> mono.core.math -> math.sqrt
|> mono.core.strings -> strings.trim : clean

[i32]main()
|   n ^= parse.int32(clean(" 81 "))? else 0
|   echo(cstr(sqrt(n->f64)))
|   return 0
```

Imports also fit on one line, separated by commas, as in `use mono.core.bytes, mono.core.math -> math.sqrt`. Both forms can be mixed in one file.

A function inside a namespace is imported by its full name and is then called by its short name or by its alias. For example, `use mono.core.strings -> strings.reverse : rev` gives `rev("abc")`. Its private helpers keep working, since the module is compiled whole and `->` only chooses which names you see. An alias renames one function, never a whole module. Generic functions cannot be imported by name yet.

Each file must import the module that provides a namespace before naming it. If `main.ms` imports both `mono.json` and `report.ms`, `report.ms` still needs its own `use mono.json` to write `json.parse` or `json.Value`. A selective import such as `use lib -> ns.f` also makes the namespace visible.

Values received from another file retain their public fields and methods. Private functions and members remain local to the declaring module. Visibility rules do not restrict native access or prevent another file from declaring its own `[extern]` block.

Top-level structs and enums of one package share a program-wide scope. Two modules cannot both declare a top-level `Item`. Use namespaces to distinguish `a.Item`, `b.Item` and a top-level `Item`.

For a short struct name, the compiler checks the current namespace first, then the top level, then a unique match in other namespaces. If the last step finds several matches, specify the full name.

### Projects

A project is a folder with `monoscript.toml`. Single files still work without one.

| Command | Action |
| --- | --- |
| `ms new NAME` | Create a project in a new folder |
| `ms init` | Make a project of the current folder. Existing files are kept |
| `ms run [-- ARGS]` | Run the entry file. Arguments after `--` go to the program |
| `ms build` | Write a native executable to `build/` |
| `ms test` | Run every file with `@test` functions in the module folders and `tests/` |
| `ms check` | Check the entry file and everything it imports. In a library, check its main module |
| `ms clean` | Delete `build/`, but only if `ms build` created it |

The commands also work from a subfolder of the project. Compiler flags follow the command, as in `ms build --offOptimization`.

```toml
[package]
name = "myapp"
version = "0.1.0"

[build]
entry = "src/main.ms"      # default
output = "myapp"           # default: the package name
paths = ["src"]            # default: folders where use looks for modules

[dependencies]
utils = { path = "../utils", effects = ["fs.read"] }
```

`use config` looks next to the importing file and in every folder from `paths`, so a file in `tests/` can import a module from `src/`. Finding the same module in two places is an error.

#### Dependencies

A dependency is another project on disk. The key must match its package name. `use utils` imports `utils.ms` from its module folders and `use utils.text` imports `text.ms`.

```ms
use utils

[i32]main()
|   utils.Item item = utils.make(21)
|   echo(item.name)
|   return 0
```

Every top-level name of a dependency carries the package name: `utils.Item`, `utils.make`, `utils.LIMIT`. Both packages can declare `Item` without a conflict. Inside its own package the name stays short. Importing a function by name, as in `use utils -> make`, makes the short name available. A top-level namespace is written `utils.json.parse`, unless it has the same name as the package.

`effects` lists what the dependency may do, with the names from [Effects](#effects) and groups such as `fs.*`. Without the list it may do nothing outside the program. The compiler checks every function in the imported modules and every global initializer, and rejects the build with E0423 when an effect is not allowed. `state.read` and `state.mutate` never need permission. C code needs `ffi`, `mem.unsafe` and usually `unknown`, which allows anything. A callback passed from your code counts as your effect. A package cannot give its own dependencies more than it was given.

The list has no paths: `fs.read` allows reading any file.

#### Plugin memory

A [plugin](#plugins) may use 16 MiB in one call. `[plugins]` changes the limit. All numbers are whole MiB from 1 to 4096.

```toml
[plugins]
memory = 32                # every plugin of this package
max_memory = 256           # cap for all plugins of the program, dependencies included

[plugins.limits]
image = 128                # one plugin: image.wasm
utils.parser = 64          # parser.wasm of the package utils
```

A dependency keeps the limits from its own manifest, so there is nothing to repeat. An entry such as `utils.parser` replaces them, and the manifest closest to the program wins. `max_memory` counts only in the project you build and lowers anything above it.

`ms build`, `ms --compile` and `--verify` warn about every plugin with more than 64 MiB and name the manifest that set the limit. The limit is stored in the executable.

### Testing

A function marked `@test` is a unit test. It lives next to the code it checks and sees the module's `@private` functions. `ms run` and `ms --compile` leave tests out, and `ms test` runs them instead of `main`.

```ms
use
|> mono.tests

[result<i32>]half(i32: n)
|   if n % 2 != 0
|   |   return err(1, "odd: " + n)
|   return ok(n / 2)

[void]half_of_ten() @test
|   assert_eq(half(10).value, 5)

[result<void>]odd_is_an_error() @test
|   assert_err(half(3))
|   n ^= half(8)?
|   assert(n == 4, "half of 8")
|   return ok()
```

```text
$ ms test half.ms
  ok    half_of_ten
  ok    odd_is_an_error

2 passed, 0 failed
```

A test is a top-level function without parameters that returns `void` or `result<void>`. It cannot be generic, a method, a local function or `@entry`, and ordinary code cannot call it. A test fails on any panic, including a failed assertion, or when it returns an error, for example through `?`. Tests run in declaration order in one process, and the remaining tests still run after a failure. Global variables are initialized once before the first test. `ms test` exits with code 1 if any test failed. A program run with `ms test` does not need `main`. A larger example with a table-driven test and `assert_panics` is in [unit_tests.ms](tests/frontend/examples/unit_tests.ms).

`mono.tests` provides the assertions, written in MONOSCRIPT on top of `panic`.

| Function | Fails when |
| --- | --- |
| `assert(cond)`, `assert(cond, msg)` | `cond` is false |
| `assert_eq(got, want)` | the values differ, the message shows both |
| `assert_err(r)` | the result is not an error |
| `assert_panics(f)` | calling `f` does not panic |
| `fail(msg)` | always |

A failed assertion reports the call site in the test file. A panic does not roll back changes to globals or files. Keep tests independent and clean up resources in `finally`. See the [module test walkthrough](examples/09-modules-tests/README.md).

## Standard library modules

Import a module with `use`. Functions generally live under the namespace in the second column. Types such as `Option<T>`, `bytes` and `StringBuilder` are available directly.

| Import | Common names |
| --- | --- |
| [`mono.core.os`](mono/std/core/os.ms) | [`os.args()`](#command-line-arguments), [`os.env(name)`](#environment-variables) |
| [`mono.core.strings`](mono/std/core/strings.ms) | [`strings`](#strings-and-parsing), [`StringBuilder`](#stringbuilder) |
| [`mono.core.parse`](mono/std/core/parse.ms) | [`parse.int32`, `parse.uint64Base`, `parse.float64`, `parse.bool`](#parsing-numbers) |
| [`mono.fmt`](mono/std/fmt.ms) | [`fmt.int`, `fmt.fixed`, `fmt.right`](#formatting-numbers-and-text) |
| [`mono.core.arrays`](mono/std/core/arrays.ms) | [`arrays.sort`, `arrays.sortBy`, `arrays.groupBy`, `arrays.binarySearch`](#collections) |
| [`mono.core.maps`](mono/std/core/maps.ms) | [`maps.keys`, `maps.sortedKeys`, `maps.getOr`, `maps.merge`](#collections) |
| [`mono.core.collections`](mono/std/core/collections.ms) | [`pair<T, Q>`, `set<T>`, `deque<T>`, `priorityQueue<T, P>`](#collections) |
| [`mono.core.option`](mono/std/core/option.ms) | [`Option<T>`](#late-fields-and-option) |
| [`mono.core.bytes`](mono/std/core/bytes.ms) | [`bytes`](#binary-data) |
| [`mono.core.math`](mono/std/core/math.ms) | [`math.sqrt`, `math.clamp`, `math.roundTo`, `math.tryAdd`](#math) |
| [`mono.random`](mono/std/random.ms) | [`random.Generator`, `random.shuffle`, `random.secureBytes`](#random-numbers) |
| [`mono.text.utf8`](mono/std/text/utf8.ms) | [`utf8.points`, `utf8.slice`, `utf8.Decoder`](#unicode-text) |
| [`mono.text.unicode`](mono/std/text/unicode.ms) | [`unicode.lower`, `unicode.same`, `unicode.nfc`](#unicode-text) |
| [`mono.encoding`](mono/std/encoding.ms) | [`encoding.toHex`, `encoding.toBase64`, `encoding.fromBase64Url`](#hex-and-base64) |
| [`mono.core.time`](mono/std/core/time.ms) | [`time.now`, `time.monotonic`, `time.parseRfc3339`, `time.sleepMillis`](#time) |
| [`mono.log`](mono/std/log.ms) | [`log.create`, `log.capture`](#logging) |
| [`mono.core.fs`](mono/std/core/fs.ms) | [`fs.readFile`, `fs.writeFile`, `fs.walk`](#files) |
| [`mono.core.path`](mono/std/core/path.ms) | [`path.join`, `path.normalize`](#paths) |
| [`mono.net.socket`](mono/std/net/socket.ms) | [`NetAddress`, `NetCancel`, `sockets.resolve`, `sockets.reason`](#networking) |
| [`mono.net.tcp`](mono/std/net/tcp.ms) | [`tcp.connect`, `tcp.listen`](#networking) |
| [`mono.net.url`](mono/std/net/url.ms) | [`url.parse`, `url.resolve`, `url.parseQuery`, `url.encode`](#urls) |
| [`mono.net.http`](mono/std/net/http.ms) | [HTTP and HTTPS client](#http-client) |
| [`mono.net.httpserver`](mono/std/net/httpserver.ms) | [HTTP/1.1 server](#http-server) |
| [`mono.net.udp`](mono/std/net/udp.ms) | [`udp.bind`](#networking) |
| [`mono.json`](mono/std/json.ms) | [`json.Value`, `json.parse`, `json.stringify`, `json.Lines`, `json.Writer`](#json) |
| [`mono.csv`](mono/std/csv.ms) | [`csv.parse`, `csv.Reader`, `csv.line`](#csv) |
| [`mono.tests`](mono/std/tests.ms) | [`assert`, `assert_eq`, `assert_err`, `assert_panics`](#testing) |

### Standard streams

These built-ins need no import. `echo(text)` writes a line to stdout, `print(text)` omits the newline and `eecho(text)` writes a line to stderr. `input()` reads one line from stdin and returns `result<string>`.

```ms
[i32]main()
|   while true
|   |   line ^= input()
|   |   if !line.ok
|   |   |   if line.code == 7: break
|   |   |   eecho(line.error)
|   |   |   return 1
|   |   echo(line.value)
|   return 0
```

An empty line succeeds with `""`. End of input before any bytes returns code 7. A final line without a newline still succeeds. The [reader](mono/std/io/io.d) strips the line ending, rejects embedded NUL bytes and accepts up to 65,535 bytes of content per line. Use a file argument to `ms run` so the program can read stdin.

### Collections

| Operation | Behavior |
| --- | --- |
| `arrays.sort(a)`, `arrays.reverse(a)` | Mutate the array. `sorted` and `reversed` return new arrays. |
| `arrays.filter(a, keep)`, `arrays.mapped(a, f)` | Select elements or transform each element into a new array. |
| `arrays.contains(a, x)`, `arrays.count(a, x)`, `arrays.indexOf(a, x)` | Test membership, count matches or find the first index. |
| `arrays.insert(a, i, x)`, `arrays.removeAt(a, i)`, `arrays.clear(a)` | Change the contents in place. |
| `arrays.sortBy(a, key)`, `arrays.sortWith(a, less)` | Stable sorts in place, by a key or by your own order. |
| `arrays.binarySearch(a, x)`, `arrays.lowerBound(a, x)`, `arrays.upperBound(a, x)` | Search a sorted array: the first equal element or -1, the first element not less than `x`, the first one greater. |
| `arrays.fold(a, start, f)`, `arrays.groupBy(a, key)` | Reduce to one value from left to right. Split into a map of arrays. |
| `arrays.any(a, f)`, `arrays.all(a, f)`, `arrays.indexWhere(a, f)` | Check elements with a function and stop at the first answer. |
| `maps.keys(m)`, `maps.values(m)`, `maps.entries(m)` | Collect keys, values or pairs in iteration order. |
| `maps.getOr(m, k, fallback)`, `maps.getOrInsert(m, k, fallback)` | Both return the fallback for a missing key. Only the second stores it. |
| `maps.merge(a, b)` | Return a new map. Values in `b` win on duplicate keys. |
| `maps.filter(m, keep)`, `maps.mapValues(m, f)` | Filter by key and value or transform values while keeping keys. |
| `maps.sortedKeys(m)`, `maps.fold(m, start, f)` | Keys in ascending order. Reduce the pairs to one value. |

`pair<T, Q>` has fields `first` and `second`. A `set<T>` stores unique keys and supports `add`, `remove`, `contains`, `len` and `values`. `set<i32> s = set([1, 2])` starts with elements. `union`, `intersection`, `difference` and `symmetricDifference` return a new set, `isSubset` and `equals` compare two.

`deque<T>` adds and removes at both ends: `pushBack`, `pushFront`, `popBack`, `popFront`, `at(i)`, `len`, `values`, `clear`. `priorityQueue<T, P>` gives back the value with the smallest priority: `push(value, priority)`, `pop`, `peek`, `peekPriority`, `len`. Values with equal priorities leave in the order they came. Taking from an empty queue panics.

```ms
use mono.core.maps, mono.core.collections

[void]main()
|   map<string, i32> counts = {"red": 2}
|   counts["blue"] = maps.getOr(counts, "blue", 0) + 1
|   set<string> colors = set()
|   for key in maps.keys(counts)
|   |   colors.add(key)
|   echo(cstr(colors.len()))      // 2
```

```ms
use mono.core.arrays, mono.core.collections

[struct]Task
|   string name = ""
|   i32 size = 0
|   [void]init(string: name, i32: size)
|   |   self.name = name
|   |   self.size = size

[i32]main()
|   array<Task> tasks = [Task("wash", 3), Task("cook", 5), Task("read", 3)]
|   arrays.sortBy(tasks, [i32](Task: t) -> t.size)
|   echo(tasks[1].name)                            // read: "wash" and "read" kept their order
|   echo(cstr(arrays.fold(tasks, 0, [i32](i32: sum, Task: t) -> sum + t.size)))    // 11
|   priorityQueue<string, i32> next = priorityQueue()
|   for t in tasks
|   |   next.push(t.name, -t.size)
|   echo(next.pop())                               // cook, the largest
|   return 0
```

| Operation | Time | Notes |
| --- | --- | --- |
| `sort`, `sorted` | O(n log n) on average, O(n²) at worst | in place, **not stable**, numbers and strings |
| `sortBy`, `sortWith` | O(n log n) always | **stable**, memory for n more elements. `sortBy` computes each key once |
| `binarySearch`, `lowerBound`, `upperBound` | O(log n) | the array has to be in ascending order |
| `fold`, `groupBy`, `any`, `all`, `indexWhere`, `maps.fold` | O(n) | groups and their elements keep the order of the array |
| `maps.sortedKeys` | O(n log n) | |
| set operations on n and m elements | O(n + m) on average | the arguments stay as they are |
| `deque`: both ends | O(1) amortized | `at` is O(1) |
| `priorityQueue`: `push`, `pop` | O(log n) | `peek` is O(1) |

### Binary data

Import `mono.core.bytes` for a mutable byte buffer. `get`, `set`, `resize` and `slice` return results. `append` accepts a byte, an `array<u8>` or another buffer. `fromString` copies string bytes into the buffer. `toString()` rejects malformed UTF-8 and NUL bytes.

```ms
use mono.core.bytes

[i32]main()
|   bytes packet = bytes()
|   packet.appendU16BE(8080)
|   port ^= packet.readU16BE(0)? else: eecho(error.error); return 1
|   echo(cstr(port))
|   return 0
```

Use `read`, `write` or `append` with `U16`, `U32`, `U64`, `I16`, `I32`, `I64`, `F32` or `F64` and a byte order suffix, such as `readI32LE`. `BE` means big-endian and `LE` means little-endian. Offsets count bytes. `F32` is `float` and `F64` is `f64`, both in IEEE 754 format.

### Hex and Base64

`mono.encoding` turns an `array<u8>` into text and back. The `from` functions return `result<array<u8>>`.

| Function | Text |
| --- | --- |
| `encoding.toHex(data)`, `encoding.fromHex(text)` | two digits for a byte. Writes lower case, reads both |
| `encoding.toBase64(data)`, `encoding.fromBase64(text)` | `+`, `/` and `=` up to a multiple of four |
| `encoding.toBase64Url(data)`, `encoding.fromBase64Url(text)` | `-`, `_` and no `=`, for addresses and tokens |
| `encoding.fromBase64Loose(text)` | both alphabets, with `=` or without, spaces and line breaks anywhere |

Reading is strict except for `fromBase64Loose`. A character from the other alphabet, a space, wrong padding and extra bits in the last character are errors with code 1. The message names the byte. So one value has only one Base64 spelling, which matters when you compare or sign the text.

```ms
use mono.encoding, mono.text.utf8

[i32]main()
|   echo(encoding.toBase64(utf8.toBytes("hello")))         // aGVsbG8=
|   data ^= encoding.fromBase64("aGVsbG9=")? else: echo(error.error); return 0
|   return 1
```

### Math

- `mono.core.math` supplies numeric helpers such as `math.min`, `math.max`, `math.clamp`, `math.sqrt`, `math.pow`, `math.isNaN` and `math.isFinite`. Trigonometric functions use radians.
- For signed 64-bit arithmetic, `math.checkedAdd`, `math.checkedSub`, `math.checkedMul` and `math.checkedPow` return `result<i64>`. Error code 1 indicates overflow. A negative exponent gives code 2.
- `math.tryAdd`, `trySub`, `tryMul`, `tryDiv`, `tryNeg` and `tryPow` do the same for every integer type, from `i8` to `u64`. Both numbers and the result have one type. Division by zero gives code 2.
- `math.roundEven(x)` rounds halves to the even neighbour: 2.5 and 1.5 both give 2.0. `math.roundTo(x, digits)` keeps so many digits after the point. It rounds the exact binary value, so `roundTo(2.675, 2)` is 2.67.
- `/` and `%` on integers cut towards zero. `math.floorDiv(-7, 2)` is -4 and `math.floorMod(-7, 3)` is 2, which suits an index that goes round.

### Random numbers

`mono.random` has two separate parts. `random.Generator(seed)` repeats the same numbers for the same seed on every system and in every version. Use it for tests, games and simulations. `random.secureBytes(count)` returns `result<array<u8>>` with random bytes from the operating system. Use it for keys, tokens and passwords, because the numbers of a `Generator` can be predicted.

```ms
use mono.random, mono.encoding

[i32]main()
|   random.Generator g = random.Generator(42)
|   echo(cstr(g.int(1, 7)))                                // a dice roll, the same on each run
|   array<string> names = ["Ann", "Bob", "Eve"]
|   random.shuffle(names, g)
|   token ^= random.secureBytes(16)? else: eecho(error.error); return 1
|   echo(encoding.toBase64Url(token))
|   return 0
```

| Function | Result |
| --- | --- |
| `g.next()` | any `u64` |
| `g.int(lo, hi)`, `g.long(lo, hi)` | `i32` or `i64` from `lo` up to but not including `hi`, all equally likely |
| `g.fraction()`, `g.chance(p)` | `f64` from 0.0 up to but not including 1.0. `true` with probability `p` |
| `random.shuffle(a, g)` | random order in place |
| `random.pick(a, g)`, `random.sample(a, count, g)` | one element. A new array of `count` different elements |
| `random.fresh()` | `result<random.Generator>` with a seed from the system, different on each run. Not for secrets |

An empty range or an empty array panics. The algorithm is SplitMix64. `spawn` copies the generator, so give each task its own seed.

### Time

`mono.core.time` keeps two clocks apart. `time.monotonic()` never goes back and is for measuring. `time.now()` is the wall clock, which can jump, and is for dates and exchange with other programs.

```ms
use mono.core.time

[i32]main()
|   time.Instant start = time.monotonic()
|   time.sleepMillis(20)
|   if start.elapsed() > time.millis(10): echo("slept")
|
|   time.Timestamp t = time.parseRfc3339("2026-12-26T10:00:00+03:00")? else: echo(error.error); return 1
|   echo(cstr(t.seconds))                                    // 1798268400
|   echo(t.withOffset(0).rfc3339()? else "?")                // 2026-12-26T07:00:00Z
|   echo(time.fromUnixMillis(1500).rfc3339()? else "?")      // 1970-01-01T00:00:01.500Z
|   return 0
```

| Call | Result |
| --- | --- |
| `time.nanos(n)`, `micros`, `millis`, `seconds`, `minutes`, `hours` | A `time.Duration` from an `i64` |
| `d.nanos`, `d.millis()`, `d.seconds()` | Nanoseconds, whole milliseconds with the rest dropped, seconds as `f64` |
| `a + b`, `a - b`, `a < b`, `a > b`, `a == b` | Arithmetic and comparison of durations |
| `time.monotonic()` | A `time.Instant` |
| `start.elapsed()`, `later.since(earlier)` | The `time.Duration` between two instants |
| `time.sleepMillis(n)`, `time.sleepFor(d)` | Sleep for at least this long. Zero and negative values return at once |
| `time.now()` | The current `time.Timestamp` in UTC |
| `time.fromUnix(seconds)`, `time.fromUnixMillis(ms)` | A `time.Timestamp` in UTC. Negative numbers are moments before 1970 |
| `t.seconds`, `t.nanos`, `t.unixMillis()` | Unix seconds, nanoseconds after them, Unix milliseconds |
| `t.withOffset(minutes)` | The same moment written with another offset, from -1439 to 1439 minutes |
| `time.parseRfc3339(text)` | `result<time.Timestamp>` |
| `t.rfc3339()`, `t.rfc3339(digits)` | `result<string>` |

- **Duration.** It holds up to about 292 years. Creation, `+` and `-` stop at the limit instead of wrapping.
- **Instant.** The number inside has no meaning by itself. Do not store it or send it to another process. On Linux the clock does not count the time the computer was suspended.
- **Parsing.** The form is `2026-12-26T10:00:00Z` or the same with an offset such as `+03:00`, which is required. `t` and `z` may be lower case. A space instead of `T`, missing seconds, an offset without a colon and text around the time are error 1. An impossible date, time or offset is error 2. The fraction can have any number of digits, and those after the ninth are dropped. The offset is kept, but `-00:00` becomes UTC.
- **Leap seconds.** Unix time has no place for them, so `23:59:60` is error 2.
- **Writing.** Offset 0 is written as `Z`. `rfc3339()` writes 0, 3, 6 or 9 digits after the point, as few as keep the value. `rfc3339(digits)` writes exactly 0 to 9 digits and drops the rest without rounding. A year outside 0000 to 9999 is error 2.
- **Wrong arguments.** An offset or a number of digits outside the range panics.
- **Local time.** There is no time zone database. `time.current()` and `time.local()` give local time, `time.utc()` UTC and `time.date()` the local date, all as `result<string>` in `YYYY-MM-DD HH:MM:SS` or `YYYY-MM-DD` format. `time.sleep(seconds)` takes a `u32`.

### Logging

`mono.log` writes one line per record to stderr, so stdout stays free for the output of the program.

```ms
use mono.log

[void]connect(log.Logger: logger, string: host)
|   logger.info("connected", {"host": host})

[i32]main()
|   log.Logger logger = log.create()
|   connect(logger.with({"id": "7"}), "db.local")
|
|   log.Logger seen = log.capture()                  // in a test
|   connect(seen, "test")
|   echo(seen.records[0].message + " " + seen.records[0].fields["host"])   // connected test
|   return 0
```

```text
time=2026-12-26T10:00:00.123Z level=INFO msg=connected id=7 host=db.local
```

| Call | Result |
| --- | --- |
| `log.create()`, `log.create(level)` | A `log.Logger` that writes to stderr. The default level is `Info` |
| `log.capture()` | A logger that writes nothing and keeps every record in `logger.records` |
| `logger.debug(text)`, `info`, `warn`, `error` | Write a record. The second argument, if any, is a `map<string, string>` of fields |
| `logger.with(fields)` | A logger with the same output that adds these fields to every record |
| `logger.level = log.Level.Debug`, `logger.enabled(level)` | Records below the level are dropped |
| `log.format(record)` | The line for a `log.Record`, without the newline |

- **Contents.** A record holds the time, the level, the message and the fields you passed. Environment variables, arguments, the process number and the host name are never added. The library does not read any settings from the environment either.
- **Fields.** Values are strings, use `cstr(x)` for the rest. They keep their order. A field of the call replaces the field of `with` with the same name.
- **Escaping.** Text that is empty or contains a space, `=`, `"`, `\` or a control character is written as a JSON string. Text from outside cannot start a new record or add a field.
- **Tests.** Take `log.Logger` as a parameter and pass `log.capture()`. Child loggers from `with` add to the same `records`. A logger given to `spawn` is copied, so what the task captures stays in the task.
- **Effects.** Writing a record needs `io.stderr`, `time.read` and `state.mutate`. The output cannot be a function of your own: a call through a field has the effect `unknown`, and it would spread to everything that logs.

### Strings and parsing

Use `strings.trim`, `strings.indexOf`, `strings.concat` and `parse.int32` in new code. Older code can use the global names `strim`, `strfind`, `scat` and `toInt`.

The `strings` namespace also provides `substr`, `startsWith`, `endsWith`, `count`, `isNumeric`, `isSpace`, `split`, `join`, `reverse`, `lower`, `upper` and `toArray`. Offsets and lengths count bytes. Reversing bytes can break UTF-8. Case conversion handles ASCII. [`mono.text`](#unicode-text) handles other alphabets.

```ms
use mono.core.strings, mono.core.parse

[i32]main()
|   string text = strings.trim(" 8080 ")
|   i32 port = parse.int32(text)? else 80
|   echo(cstr(port))
|   return 0
```

### Unicode text

A string holds bytes, and a character outside ASCII takes two to four of them. `mono.text.utf8` works with code points, but every offset is still a byte offset.

| Function | Result |
| --- | --- |
| `utf8.isValid(s)`, `utf8.errorAt(s)` | whether the text is UTF-8. The first wrong byte or -1 |
| `utf8.toBytes(s)`, `utf8.fromBytes(data)`, `utf8.repair(s)` | conversion, with an error for wrong bytes. `repair` puts U+FFFD in their place |
| `utf8.count(s)`, `utf8.points(s)`, `utf8.fromPoints(a)`, `utf8.encode(point)` | number of code points. An array of them and back |
| `utf8.at(s, i)`, `utf8.next(s, i)`, `utf8.previous(s, i)` | the code point at byte `i` and where its neighbours start |
| `utf8.isBoundary(s, i)`, `utf8.floor(s, i)`, `utf8.ceil(s, i)` | whether the text can be cut here. The nearest place before or after |
| `utf8.slice(s, start, end)` | `result<string>`, an error inside a character |
| `utf8.truncate(s, maxBytes)` | the longest start that fits and has no cut character |
| `utf8.substr(s, start, count)`, `utf8.offset(s, n)` | the same as `substr` in code points. The byte where code point `n` starts |

`utf8.Decoder` reads bytes that come in parts. A character cut between two parts waits for the second one. Set `lossy = true` to replace wrong bytes instead of failing.

```ms
use mono.text.utf8, mono.text.unicode

[i32]main()
|   string text = "Привет"
|   i32 i = 0
|   while i < len(text)
|   |   echo(cstr(utf8.at(text, i)))
|   |   i = utf8.next(text, i)
|   echo(utf8.truncate(text, 5))                   // Пр
|   echo(unicode.upper(text))                      // ПРИВЕТ
|   echo(cstr(unicode.same("Straße", "STRASSE")))  // true
|   return 0
```

`mono.text.unicode` has `lower`, `upper` and `fold` for case, `nfc`, `nfd`, `nfkc` and `nfkd` for normalization, and `same(a, b)`, which ignores case and the way accents are written. `lower` and `upper` turn one character into one, whatever the language. Use `fold` or `same` to compare. Wrong bytes become U+FFFD.

The tables come from utf8proc and are built into the compiler's library, so the result does not depend on the system. `unicode.version()` returns their version, now 18.0.0. [third_party/README.md](third_party/README.md) tells how to update them.

### Parsing numbers

Every function in `mono.core.parse` returns a `result` and never panics on bad input.

| Function | Result |
| --- | --- |
| `parse.int8`, `int16`, `int32`, `int64` | `i8`, `i16`, `i32`, `i64` in base 10. Use `int64` for `isize` |
| `parse.uint8`, `uint16`, `uint32`, `uint64` | `u8`, `u16`, `u32`, `u64` in base 10. Use `uint64` for `usize` |
| `parse.int8Base(text, base)` through `parse.uint64Base(text, base)` | The same eight types in any base from 2 to 36 |
| `parse.float32`, `parse.float64` | `float`, `f64` |
| `parse.bool` | `i1` |

```ms
use mono.core.parse

[i32]main()
|   u8 red = parse.uint8Base("FF", 16)? else 0
|   f64 ratio = parse.float64("2.5e-3")? else 0.0
|   echo(cstr(red) + " " + cstr(ratio))       // 255 0.0025
|   result<i8> small = parse.int8("128")
|   echo(cstr(small.code) + " " + small.error) // 2 integer is outside i8 range
|   return 0
```

| Code | Meaning |
| --- | --- |
| 1 | The text is not a number, or not `true` or `false` |
| 2 | The number does not fit the type |
| 3 | The base is not from 2 to 36. This is checked before the text |

The whole text must match. These rules have no exceptions:

- **Spaces.** None are allowed, neither at the ends nor inside. Call `strings.trim` first if you need to. Empty text is error 1.
- **Separators and prefixes.** `1_000`, `1,000` and `0x1f` are errors. In a base above 33 `x` is an ordinary digit, so `0x1f` is a number in base 36. Leading zeros are fine.
- **Sign.** One `+` or `-` may come first, for unsigned types too. There `-0` is 0 and any other negative number is error 2.
- **Digits.** After 9 come the letters `a` to `z` in either case. A digit that is not below the base is error 1.
- **Overflow.** An integer never wraps and is never clamped. Integers are read from left to right and the first problem is reported, so a number that is already too large gives code 2 even if letters follow it.

Floating-point text is decimal digits with an optional `.` and an optional exponent, `e` or `E` with an optional sign. At least one digit is needed before the exponent, on either side of the point, so `5.` and `.5` are accepted and `.` is not. The result is the nearest value of the type, and an exact tie goes to the even one. A number too large for the type is error 2. A number too small becomes zero and keeps its sign. `-0` gives `-0.0`.

`nan`, `inf` and `infinity` are accepted in any case with an optional sign. The sign of `nan` is ignored. Hexadecimal floats and `nan(...)` are errors.

`parse.bool` accepts exactly `true` and `false` in lower case.

### Formatting numbers and text

`cstr(x)` gives the usual text of any number or boolean: decimal for integers, the shortest text that reads back as the same value for `float` and `f64`. Import `mono.fmt` for other bases, a fixed number of decimals and alignment.

| Function | Result |
| --- | --- |
| `fmt.int(x, base)`, `fmt.uint(x, base)` | An integer in a base from 2 to 36. `int` takes `i64` and `uint` takes `u64`. Smaller types widen by themselves |
| `fmt.fixed(x, precision)` | An `f64` or `float` with exactly `precision` decimals, from 0 to 1074 |
| `fmt.left(text, width)`, `fmt.right`, `fmt.center` | Text placed at the left, right or center of a field and padded with spaces |
| `fmt.left(text, width, fill)`, `fmt.right`, `fmt.center` | The same with another fill character |
| `fmt.zeros(text, width)` | Zeros on the left, after a leading `+` or `-` |

```ms
use mono.fmt

[i32]main()
|   echo(fmt.int(-255, 16))                     // -ff
|   echo(fmt.zeros(fmt.uint(10, 2), 8))         // 00001010
|   echo(fmt.left("total", 8, '.') + fmt.right(fmt.fixed(9.5, 2), 8)) // total...    9.50
|   echo(fmt.zeros("-5", 4))                    // -005
|   return 0
```

- **Integers.** Letters are lower case, use `strings.upper` for upper case. A negative number is a minus and its magnitude, not two's complement. There is no prefix, no leading zeros and no `+`. `parse` with the same base reads the text back.
- **Rounding.** `fixed` rounds the exact binary value to the nearest decimal, and an exact tie goes to the even digit. `fmt.fixed(2.5, 0)` is `2`. `fmt.fixed(1.005, 2)` is `1.00`, because the stored value is slightly below 1.005. With precision 0 there is no point. There is never an exponent.
- **Special values.** `nan` has no sign. Infinity is `inf` or `-inf`. The precision does not affect them. A negative zero, or a negative number rounded to zero, keeps the minus as in `-0.00`.
- **Width** counts UTF-8 characters (code points), not bytes, so `fmt.left("да", 4)` adds two spaces. A combining mark counts as one more character, and a wide character such as an emoji as one. Text that already has the width, a zero width and a negative width leave the text unchanged. Text is never cut. If `center` cannot split the padding evenly, the extra character goes to the right.
- **Fill** is a `char`, which is one byte, so use an ASCII character. `zeros` does not look at the text after the sign, so `inf` becomes `00inf`.
- **Wrong arguments.** A base outside 2 to 36 and a precision outside 0 to 1074 are mistakes in the program and panic.

### StringBuilder

Use `StringBuilder` from `mono.core.strings` to assemble a string incrementally.

```ms
use
|> mono.core.strings

[i32]main()
|   StringBuilder sb = StringBuilder(128)
|   sb.append("port")
|   sb.appendChar('=')
|   sb.appendLine(cstr(8080))
|   string config = sb.build()
|   sb.clear()
|   print(config)
|   return 0
```

`StringBuilder()` starts empty. Pass a string for initial text or an `i32` for initial capacity. `length()` and `capacity()` count bytes. `reserve(n)` ensures space for at least `n` bytes without changing the content. Negative capacities panic.

`append` accepts a string, a `char` or an `array<char>`. `appendChar` also writes a single byte. `appendLine()` writes a single LF, and `appendLine(text)` writes the text followed by LF. `build()` copies the current content into an independent string and panics if the buffer contains a NUL byte. `clear()` resets the length and keeps the allocated storage.

A string holds at most 2147483647 bytes, and appending past that panics. `fits(n)` tells whether `n` more bytes still fit. `--verify-strict` proves this by itself for literals, numbers and loops over a string or a range with a known bound. For text of unknown length, ask first:

```ms
use mono.core.strings

[string]joinRows(array<string>: rows)
|   StringBuilder sb = StringBuilder()
|   for row in rows
|   |   if !sb.fits(len(row)): return "too long"
|   |   sb.append(row)
|   return sb.build()

[i32]main()
|   echo(joinRows(["a", "b"]))
|   return 0
```

### Paths

Import `mono.core.path` for lexical operations. These functions never query the filesystem or resolve symlinks. Linux uses `/` and Windows accepts both slash styles. `path.SEPARATOR` is the native directory separator and `path.PATH_SEPARATOR` separates entries in a search path.

| Call | Result |
| --- | --- |
| `path.join(a, b)`, `path.join(parts)` | Combine components. A rooted component resets the preceding path. |
| `path.split(p)` | Nonempty components without the root, drive or UNC share. |
| `path.normalize(p)` | Collapse duplicate separators, `.` and matching `..` components. An empty relative path becomes `.`. |
| `path.basename(p)` | Last component, ignoring trailing separators. |
| `path.dirname(p)`, `path.parent(p)` | Parent directory, or `.` for a simple filename. |
| `path.extension(p)`, `path.stem(p)` | Last suffix including the dot, and basename without that suffix. A leading dot alone does not start a suffix. |
| `path.changeExtension(p, ext)` | Replace the last suffix. Accepts a suffix with or without a dot. An empty suffix removes the extension. |
| `path.isAbsolute(p)`, `path.isRelative(p)` | Windows absolute paths require a drive and root or a UNC share. |
| `path.relative(base, target)` | Path from a directory to the target. Returns the normalized target for different volumes or incompatible roots. |

### Files

Run this example in a fresh directory. It creates `project/src` and overwrites `project/src/notes.txt` if the file exists.

```ms
use
|> mono.core.fs
|> mono.core.path

[result<void>]run()
|   string dir = path.join("project", "src")
|   fs.mkdirAll(dir)?
|   string file = path.join(dir, "notes.txt")
|   fs.writeFile(file, "first\n")?
|   fs.appendFile(file, "second\n")?
|   array<fs.FileInfo> entries = fs.readDir(dir)?
|   for entry in entries
|   |   if entry.isFile
|   |   |   echo(entry.name + " " + entry.size)
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   return 0
```

On Linux `writeFile` and `writeBytes` write to a temporary file (`.ms-*.tmp`) in the same directory and then put it in place, so a failed or interrupted write keeps the old contents and a reader never sees half of a file. A process killed during the write can leave that temporary file behind. Permissions and symbolic links are kept. The file is written in place, without this guarantee, on Windows and when it cannot be swapped: a device, a file with several hard links, an ACL or another owner, or a directory where new files are not allowed. The data is not flushed to disk, so a power loss can still lose it.

All operations return `result<T>`. Paths use UTF-8 on Windows and native filename bytes on Linux. Directory order is unspecified.

| Call | Success value and behavior |
| --- | --- |
| `fs.readFile(p)`, `fs.readBytes(p)` | Whole file as `string` or `bytes`. Text rejects NUL. |
| `fs.writeFile(p, text)`, `fs.writeBytes(p, data)` | `void`. Create a file or replace its contents. |
| `fs.appendFile(p, text)`, `fs.appendBytes(p, data)` | `void`. Create or append. |
| `fs.create(p)`, `fs.copy(src, dst)` | `void`. Create an empty file or copy contents. An existing destination is an error. |
| `fs.rename(src, dst)` | `void`. May replace an existing destination file. |
| `fs.remove(p)`, `fs.removeDir(p)` | `void`. Remove a file or link, or an empty directory, respectively. |
| `fs.mkdir(p)`, `fs.mkdirAll(p)` | `void`. Create one directory, or ensure a whole directory chain exists. |
| `fs.stat(p)` | `fs.FileInfo` describing the entry itself, including dangling links. |
| `fs.exists(p)` | `i1`. Returns `ok(false)` for a missing entry. Permission and other errors propagate. |
| `fs.isFile(p)`, `fs.isDir(p)`, `fs.isSymlink(p)`, `fs.size(p)` | Type predicates (`i1`) and size in bytes (`i64`). A missing path is an error. |
| `fs.readDir(p)` | `array<fs.FileInfo>` of direct children, excluding dot entries. |
| `fs.walk(p)` | `array<string>` of descendant paths including directories and links, prefixed by the given root. Does not descend into links. |
| `fs.removeAll(p)` | `void`. Remove a file, link or a tree. Does not follow links. Rejects roots, final dot components and parent traversal. Windows also rejects UNC and drive-relative deletion. Deletion can partially complete before an error. |

`fs.FileInfo` contains `name`, `path`, `size`, `modified`, `accessed`, `isFile`, `isDir` and `isSymlink`. Times are signed 64-bit Unix seconds. Windows reparse points count as links. Metadata is a snapshot. Use the operation result to handle changes after a check.

Compare errors with `fs.INVALID` (1), `fs.OUT_OF_RANGE` (2), `fs.NOT_FOUND` (3), `fs.PERMISSION_DENIED` (4), `fs.IO_ERROR` (6), `fs.ALREADY_EXISTS` (9), `fs.NOT_DIRECTORY` (10), `fs.IS_DIRECTORY` (11), `fs.DIRECTORY_NOT_EMPTY` (12) and `fs.NO_SPACE` (13). Reading a directory with the original text API still returns code 6.

### Networking

`mono.net.tcp` and `mono.net.udp` use blocking sockets over IPv4 and IPv6. Ports range from 0 through 65535. Bind to port 0 to let the OS pick a port.

An empty host listens on all IPv4 interfaces, the same as `"0.0.0.0"`. The host `"::"` accepts both IPv4 and IPv6. IPv4 peers always appear as `127.0.0.1`, never as `::ffff:127.0.0.1`. Write IPv6 hosts without brackets: `tcp.connect("::1", 8080)`.

`tcp.connect` tries every address of the name in the order of the system resolver until one succeeds. A bind to a name tries IPv4 addresses first. The hostname overload of UDP `sendTo` resolves a single address per call, IPv4 if the name has one. So does `sockets.resolve`, while `sockets.resolveAll` returns all addresses of both families. Import `mono.net.socket` for `sockets.host`, `sockets.port`, `sockets.format`, `sockets.resolve` and `sockets.resolveAll`.

`sockets.parse("[::1]:80")` reads an address with a port and never asks a name server. `sockets.split("example.org:80")` gives a `HostPort` with `host` and `port`, the host may be a name. `sockets.join(host, port)` is the opposite and adds brackets where IPv6 needs them.

Close each socket explicitly, including on error paths. The GC does not close sockets. Copies of a socket, including those captured by `spawn`, share a handle. Closing one closes all copies and wakes tasks waiting in `accept`, `read` or `receive` with a `socket closed` error.

```ms
use mono.net.tcp

[result<void>]sendMessage(string: host, i32: port, string: message)
|   TcpStream stream = tcp.connect(host, port)?
|   final result<void> closed
|   attempt
|   |   stream.write(message)?
|   finally
|   |   closed = stream.close()
|   return closed
```

If the write fails, `?` returns the write error after closing the stream. If the write succeeds, the caller receives the close result.

| Call | Successful result |
| --- | --- |
| `tcp.listen(host, port)`, `listener.accept()` | A `TcpListener` and a connected `TcpStream`, respectively |
| `tcp.connect(host, port)` | A connected `TcpStream` |
| `tcp.connect(host, port, ms)` | The same, but gives up after `ms` milliseconds with the error `timed out`. Zero means no limit of its own |
| `tcp.connect(host, port, ms, stop)` | The same, but `stop.cancel()` in another task ends it with the error `canceled`. `stop` is a `NetCancel` from `mono.net.socket` |
| `stream.write(text)`, `stream.write(buffer)` | Writes a string or all bytes of an `array<u8>`, looping over partial sends |
| `stream.read(buffer)` | Number of bytes read into an existing `array<u8>`. Zero with a nonempty buffer means EOF |
| `stream.readText()` | A text chunk, empty at EOF. Invalid UTF-8 is an error. Use binary reads for embedded NULs or protocol framing |
| `stream.readLine()`, `stream.readLine(limit)` | A line without its `\n` or `\r\n`. It can hold at most `limit` bytes, 65,536 by default |
| `stream.readUntil(delimiter, limit)` | An `array<u8>` with the bytes before the delimiter, which is dropped. The delimiter is a string or an `array<u8>` |
| `stream.readExact(count)` | An `array<u8>` with exactly `count` bytes |
| `stream.atEnd()` | Waits for data or EOF. `true` means nothing more will come |
| `udp.bind(host, port)` | A `UdpSocket` |
| `socket.sendTo(host, port, buffer)` | Sends one datagram from an `array<u8>` |
| `socket.receive()` | A `UdpPacket` with `data` and `peer`. Reply with `socket.sendTo(packet.peer, buffer)` |
| `listener.localPort()`, `socket.localPort()` | Assigned local port |
| `stream.peer()` | Remote `NetAddress` for a connected stream |
| `stream.shutdownWrite()` | Finish sending while keeping the read side open |
| `stream.setTimeout(ms)`, `listener.setTimeout(ms)`, `socket.setTimeout(ms)` | Set the blocking I/O timeout in milliseconds. Zero restores indefinite waits. Negative values return an error. |
| `close()` | Closes the socket for all its copies. Repeated calls are allowed |

Use `sockets.timedOut(r.code)` on a failed operation to recognize a timeout across platforms. The limit of `tcp.connect` covers the DNS lookup and all addresses of the name together. It does not apply to later reads and writes, use `setTimeout` for those. The API provides no TLS layer.

System error codes differ between platforms. `sockets.reason(r.code)` turns the code of any failed call into one of `sockets.Error`:

| Value | Meaning |
| --- | --- |
| `TimedOut` | The limit of `connect`, `resolve` or `setTimeout` expired |
| `Canceled` | `NetCancel.cancel` was called |
| `Unresolved` | The name is unknown or the name server does not answer |
| `Refused` | Nobody listens on this port |
| `Unreachable` | There is no route to the address |
| `Reset` | The connection broke |
| `Ended` | The peer closed the connection before the requested data arrived |
| `Closed` | The socket was closed on this side |
| `InUse`, `Denied` | The port is busy or the system forbids it |
| `Invalid` | A bad argument, nothing was sent |
| `Other` | Anything else, see the message |

TCP can split or combine messages. Use `readLine`, `readUntil` or `readExact` to get whole ones:

```ms
use mono.net.tcp

[result<void>]printLines(TcpStream: stream)
|   while !stream.atEnd()?
|   |   echo(stream.readLine()?)
|   return ok()
```

All reads of a stream share one buffer, so they can be mixed freely. When `readLine`, `readUntil` or `readExact` fails, the bytes that already arrived stay in the buffer: after a timeout repeat the call, and nothing is lost. If the peer closes the connection too early, the error is `connection closed`. The limit of `setTimeout` applies to each wait for data, not to the whole line.

`readText` keeps an incomplete UTF-8 sequence for the next read. For UDP, a single datagram can carry at most 65,507 payload bytes. See the [loopback example](examples/06-network/README.md).

### URLs

`mono.net.url` parses and builds addresses by RFC 3986.

```ms
use mono.net.url

[result<void>]show()
|   url.Url u = url.parse("https://example.org/a%20b/list?tag=x&tag=y#top")?
|   echo(u.host + " " + u.effectivePort())   // example.org 443
|   url.Query q = u.params()?
|   array<string> tags = q.all("tag")        // x, y
|   q.add("tag", "z & w")
|   u.setParams(q)
|   echo(u.text())                           // https://example.org/a%20b/list?tag=x&tag=y&tag=z%20%26%20w#top
|   url.Url next = url.resolve(u, "../other")?
|   echo(next.text())                        // https://example.org/other
|   return ok()
```

A `Url` has `scheme`, `user`, `host`, `port` (-1 if absent), `path`, `query` and `fragment`. They stay encoded. `segments()` returns decoded path segments, and `params()` a `Query` that keeps the order and repeated keys. An IPv6 host has no brackets. `parse` rejects spaces, control characters, letters outside ASCII and broken percent-encoding. `url.repair(text)` encodes those that a person or a server left unencoded.

`url.encode(text)` is for one query key or value, `url.encodeSegment(text)` for one path segment. Do not encode a whole URL at once: its separators would be lost.

### HTTP client

`mono.net.http` sends a blocking request from the host. It needs `net.connect`, `net.write` and `net.read` permissions. It adds no MonoVM guest imports.

```ms
use
|> mono.net.http
|> mono.json

[result<json.Value>]fetch(string: url)
|   http.Response response = http.get(url)?
|   if response.status != 200: return err("unexpected HTTP status " + response.status)
|   return json.parse(response.text()?)
```

Both `http.get(url)` and `http.request(method, url, headers, body)` return `result<http.Response>`. The method is any upper-case token except `CONNECT`. `GET`, `HEAD` and `TRACE` take an empty body. For example, `http.request("POST", url, ["Content-Type: application/octet-stream"], [65, 0, 66])` sends three bytes.

* `status` is an `i32`. Redirects, 404 and 500 are completed transfers. Inspect the status before using the body.
* `headers` is an ordered `array<string>` of response field lines without line endings. It preserves repeated fields, empty values and trailers. Interim fields count toward the limit and are discarded before the final response. Request headers use the same `"Name: value"` format.
* `body` is an `array<u8>`. Call `text()` for a `result<string>`. NUL bytes and invalid UTF-8 cause decoding to fail. Use `mono.json` to parse JSON.

Use explicit `http://` or `https://` URLs without credentials. The client ignores ambient proxies. `get` and `request` never follow redirects. HTTPS verifies the chain and hostname using libcurl's default trust settings. Set `SSL_CERT_FILE` in the host process to supply a PEM CA file for a private issuer. There is no verification bypass.

On Linux, the first request loads `libcurl.so.4` from the system. If it is missing or lacks TLS or asynchronous DNS, every request returns an error with code 2. Programs that send no requests do not need libcurl.

By default the connect timeout is 3 seconds including DNS and TLS. The entire transfer has a 5-second deadline. Each body is limited to 8 MiB. Caller-supplied headers including CRLF may total 65,536 bytes. The same separate limit covers all received header bytes including status lines, interim responses and trailers. Request fields must have a token name and a nonempty value without control characters other than tabs. The client reserves `Host`, `Content-Length`, `Transfer-Encoding`, `Connection`, `Upgrade` and `Trailer`.

Errors carry a code and a message without the URL or headers. Code 1 means invalid input, 2 means setup or transfer failure, 3 means a size limit or malformed response field, 4 means timeout, 5 means TLS handshake or certificate failure, 6 means cancellation or a closed stream and 7 means that the redirect policy stopped the request. `http.Error` names them. See the [runnable client](examples/06-network/client.ms).

An `http.Request` changes the defaults of one request. `http.send` reads the whole answer, `http.open` returns after the headers and leaves the body to be read in parts:

```ms
use mono.net.http

[result<i64>]download(string: address)
|   http.Request r = http.Request()
|   r.url = address
|   r.header("Accept", "application/octet-stream")
|   r.timeout = 0                       // no limit for the whole transfer
|   r.idleTimeout = 10000               // but no more than 10 seconds of silence
|   r.maxBody = -1
|   r.maxRedirects = 5
|   http.Stream stream = http.open(r)?
|   array<u8> buffer = make<u8>(65536)
|   i64 total = 0
|   attempt
|   |   while true
|   |   |   i32 n = stream.read(buffer)?
|   |   |   if n == 0: break
|   |   |   total += n->i64
|   finally
|   |   stream.close()
|   return ok(total)
```

| Field | Default | Meaning |
| --- | --- | --- |
| `method`, `url`, `headers`, `body` | `"GET"` | `header(name, value)`, `text(s)` and `json(s)` fill them |
| `connectTimeout`, `timeout` | 3000, 5000 | Milliseconds for the connection and for everything, redirects and reading a stream included. Zero means no limit |
| `idleTimeout` | 0 | The longest wait without a single byte |
| `maxHeaders`, `maxBody` | 65536, 8388608 | Bytes. `maxBody = -1` means no limit |
| `maxRedirects` | 0 | Zero returns the redirect itself |
| `allowDowngrade` | `false` | Whether a redirect may lead from `https` to `http` |
| `stop` | | `r.stop.cancel()` in another task ends the exchange |
| `unixSocket` | `""` | The path of a [Unix socket](#http-over-a-unix-socket) to connect to instead of the host in the URL |

* A redirect after 303, or after 301 and 302 of a `POST`, continues as `GET` without the body. 307 and 308 repeat the request as it was. `Authorization` and `Cookie` are not sent to another origin. `response.url` tells where the answer came from.
* `response.header(name)` finds a field in any letter case, `response.all(name)` returns every value of a repeated one. A `Stream` has the same methods.
* A reader that takes its time slows the server down: the program holds only a small part of the body. `readAll()` returns the rest at once. Close every stream. `close()` in another task ends a waiting read.
* `http.upload(request, length)` sends a body in parts: call `write` for each and then `finish()` for the answer. Pass -1 if the length is unknown.

#### HTTP over a Unix socket

Some local services, such as Docker Engine, serve HTTP on a Unix socket. Put its path into `unixSocket`. The connection goes to the socket, and the URL supplies the request path and the `Host` header:

```ms
use mono.net.http

[result<void>]ping()
|   http.Request req = http.Request()
|   req.unixSocket = "/var/run/docker.sock"
|   req.url = "http://localhost/_ping"
|   http.Response response = http.send(req)?
|   if response.status != 200: return err(response.status, "Docker ping failed")
|   string body = response.text()?
|   if body != "OK": return err(1, "Unexpected Docker ping response")
|   return ok()
```

* `http.send`, `http.open` and `http.upload` support it with the same timeouts, limits and cancellation.
* If the socket is missing, refuses the connection or its path is too long (over 107 bytes on Linux), the request fails with code 2. The client never falls back to TCP.
* Redirects are not followed. With `maxRedirects = 0` the redirect is returned as usual. With a larger value it is an error with code 7.
* The program needs permission to write to the socket file. Access to the socket of a Docker daemon that runs as root amounts to root rights on the host.
* It is tested on Linux. On Windows the path must belong to an `AF_UNIX` socket. Named pipes, which Docker Desktop uses there, are not supported. If libcurl was built without Unix sockets, the request fails with code 2.

### HTTP server

`mono.net.httpserver` serves HTTP/1.1 and HTTP/1.0 without TLS. Put a proxy in front of it for HTTPS. Requests are parsed by [llhttp](https://github.com/nodejs/llhttp), the parser of Node.js, which is part of the runtime.

```ms
use mono.net.httpserver

[result<void>]hello(httpserver.Request: q, httpserver.Response: r)
|   return r.send("Hello, " + q.param("name") + "\n")

[result<void>]size(httpserver.Request: q, httpserver.Response: r)
|   string body = q.text()?
|   if len(body) == 0
|   |   r.status = 422
|   |   return r.send("empty body")
|   return r.json("{\"bytes\": " + len(body) + "}")

[result<void>]answer(httpserver.Request: q, httpserver.Response: r)
|   if q.route("GET", "/hello/{name}"): return hello(q, r)
|   if q.route("POST", "/size"): return size(q, r)
|   return r.notFound()

[result<void>]run()
|   httpserver.Server server = httpserver.Server()
|   i32 port = server.listen("127.0.0.1", 8080)?
|   echo("http://127.0.0.1:" + port)
|   return server.serve(answer)
```

`serve` calls one function for every request, and `q.route(method, pattern)` tells whether the request fits. `{name}` matches one path segment and `{name...}` at the end matches the rest of the path. A `GET` route fits `HEAD` too. `r.notFound()` after all routes answers 404, or 405 if one of them fits the path but not the method. Paths with `.` or `..` segments give 400, so `{name...}` cannot lead out of a directory.

**Request.** `method`, `path`, `headers` and `remote` are ready. `header(name)`, `all(name)`, `param(name)` and `query()` read them. The body arrives only when the handler asks: `text()`, `readAll()` or `read(buffer)`.

**Response.** Set `status`, add fields with `header(name, value)` and call `send` or `json` once. For a streamed answer call `write` as many times as needed: each call sends its bytes at once. If a handler returns an error or panics, the client gets 500 without details and `server.logger` gets the reason. If the answer has already started, the connection is cut so that the client does not take it for a complete one. An error of `text()`, `readAll()`, `read` or `query()` answers 400, 408 or 413 by itself.

| Field of `Server` | Default | Meaning |
| --- | --- | --- |
| `workers` | 32 | Tasks, and so connections served at the same time. Other clients wait in the system queue |
| `maxHeaders` | 65536 | Bytes of the request line and headers, 431 above it |
| `maxBody` | 8388608 | Bytes of the body, 413 above it. -1 means no limit |
| `headerTimeout`, `bodyTimeout` | 10000, 30000 | Milliseconds to receive the whole head and the whole body, then 408 |
| `writeTimeout` | 30000 | The longest wait for a client that takes no bytes |
| `idleTimeout` | 5000 | Silence between two requests of one connection |

Handlers run in several tasks at once, and each task has its own copy of everything a handler captures. Share data through [channels](#tasks). The effects of the handler become the effects of the function that calls `serve`.

`serve` returns after `shutdown(ms)` in another task. `shutdown` stops accepting, closes idle connections and waits for the requests being answered. After `ms` milliseconds it cuts off the rest and returns an error, zero waits as long as it takes. Do not call it from a handler, send a message to another task instead.

### JSON

Use a pipe to extract one field and propagate lookup and conversion errors. Each `?` unwraps the preceding stage. The last stage already returns `result<string>`.

```ms
use mono.json

[result<string>]readName(string: line)
|   return json.parse(line)? |> .get("name")? |> .asString()
```

`mono.json` parses and writes JSON without a dynamic type. Every value is a `json.Value` with a `kind` (`json.Kind.Null`, `Bool`, `Int`, `Float`, `String`, `Array`, `Object`). Accessors return `result`, so a missing key or a wrong type is an error you can handle or pass on with `?`.

```ms
use
|> mono.json

[struct]User
|   string name = ""
|   i64 age = 0

[result<User>]userFrom(json.Value: v)
|   User u = User()
|   json.Value name = v.get("name")?
|   u.name = name.asString()?
|   json.Value age = v.get("age")?
|   u.age = age.asInt()?
|   return ok(u)

[i32]main()
|   json.Value v = json.parse("{\"name\": \"Ann\", \"age\": 31}")? else: echo(error.error); return 1
|   u ^= userFrom(v)? else: echo(error.error); return 1
|   echo(u.name)                                   // Ann
|   v.put("admin", json.boolValue(true))
|   echo(json.stringify(v))                        // {"name":"Ann","age":31,"admin":true}
|   return 0
```

| Function | Result |
| --- | --- |
| `json.parse(text)`, `json.parseWith(text, maxDepth)` | `result<json.Value>`. Error 1 is syntax, 2 is nesting deeper than the limit (512 by default), 3 is a number outside `f64`. The message starts with `json: line L, column C:` |
| `json.stringify(v)`, `json.pretty(v, indent)` | compact or indented text. NaN and infinity are written as `null` |
| `json.nullValue()`, `boolValue`, `intValue`, `floatValue`, `stringValue`, `arrayValue()`, `objectValue()` | a new value |
| `v.get(key)`, `v.at(i)` | `result<json.Value>` |
| `v.asString()`, `asBool()`, `asInt()`, `asFloat()` | `result` of the value. `asInt` also takes a float without a fractional part |
| `v.put(key, x)`, `v.add(x)`, `v.removeKey(key)` | change an object or an array. A wrong kind panics |
| `v.len()`, `v.hasKey(key)`, `v.isNull()`, `v.typeName()` | information about the value |

A number with no decimal point or exponent becomes `Int` if it fits in `i64`. Other numbers become `Float`. Strings accept UTF-8, `\u` escapes and surrogate pairs. `\u0000` is an error because MONOSCRIPT strings cannot hold NUL bytes.

Objects preserve insertion order in `v.keys` and `v.items`. A repeated key keeps the last value. Prefer `put` and `removeKey` to editing those arrays directly. If their lengths differ, `get` returns error 3 for a key without a value. The mutating methods fill missing values with `null` and drop values without keys. Serialization skips unpaired values.

#### JSON Lines

One JSON value on each line suits logs and large exports. `json.line(v)` returns a record ready to append to a file. `json.parseLines(text)` reads all values at once. `json.Lines` reads text that comes in parts, from a socket or a large file, and keeps only the current record in memory.

```ms
use mono.json

[i32]main()
|   json.Lines lines = json.Lines()
|   lines.maxRecord = 65536
|   array<string> parts = ["{\"id\": 1}\n{\"i", "d\": 2}\n"]
|   for part in parts
|   |   lines.write(part)
|   |   while lines.next()? else: echo(error.error); return 1
|   |   |   echo("" + lines.line + ": " + json.stringify(lines.value))
|   lines.finish()                 // then the same loop once more, for a last line without \n
|   return 0
```

`next()` returns `result<i1>`: `true` when `value` holds the next record and `false` when more text is needed. `maxRecord` is 1 MiB by default and `maxDepth` is 512. A longer line is error 4. The other codes are those of `json.parse`, and the line in the message is the line of the whole text. After an error, `next()` goes on with the following line. Empty lines are skipped.

#### Writing JSON in parts

`json.Writer` writes a large document without building it in memory. `take()` returns the text written since the last call.

```ms
use mono.json

[i32]main()
|   json.Writer w = json.Writer()
|   w.beginObject()
|   w.key("squares")
|   w.beginArray()
|   for i in range(4)
|   |   w.value(json.intValue(i * i))
|   |   print(w.take())            // or send it
|   w.end()
|   w.end()
|   echo(w.take())                 // together: {"squares":[0,1,4,9]}
|   return 0
```

Calls in a wrong order panic: a value without a key in an object, a second value after the end, nesting deeper than `maxDepth`. `isDone()` tells whether every bracket is closed. The writer does not look for repeated keys.

### CSV

`csv.parse(text)` returns `result<array<array<string>>>`. A field in quotes can hold separators, line breaks and doubled quotes. Lines end with `\n`, `\r\n` or `\r`. Empty lines and a byte order mark are skipped. The first record is not special, and records can have different lengths. `csv.parseWith(text, ';')` takes another separator.

`csv.line(fields)` returns one record with `\n` at the end and adds quotes only where they are needed. `csv.format(records)` writes all of them. A spreadsheet runs a field that starts with `=` as a formula, and `csv.line` does not change such fields.

`csv.Reader` reads text that comes in parts, the same way as `json.Lines`:

```ms
use mono.csv

[i32]main()
|   csv.Reader r = csv.Reader()
|   r.write("name,note\nAnn,\"two\nlin")
|   r.write("es\"\n")
|   r.finish()
|   while r.next()? else: echo(error.error); return 1
|   |   echo(r.record[0] + ": " + r.record[1])
|   echo(csv.line(["a", "b,c"]))   // a,"b,c"
|   return 0
```

Set `separator` and `maxRecord` before the first `write`. `maxRecord` is 1 MiB by default and counts the bytes of one record. Error 1 is wrong quotes and 2 is a record over the limit. The message starts with `csv: line L, column C:`, and the column counts bytes. For a quote that is never closed it is the place where the quote opens. Reading stops at the first error, because the next record cannot be found reliably.
