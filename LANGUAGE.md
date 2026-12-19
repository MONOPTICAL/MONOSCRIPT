# The MONOSCRIPT Language

The full tour: types, syntax, error handling and the native ABI. For the short pitch, see the [README](README.md).

## Paradigms

|Paradigm|Description|
|---|---|
|Imperative|`if`, `for`, `while`, mutable variables, step-by-step execution.|
|Modular|`use`, `@private` and `@overwrite`.|
|Structural|Custom `struct`s, no class inheritance.|
|Functional|Pure functions with `@pure`, lambdas with closures, pipes with `|>`.|

## Data Types

### Primitive Types

- `i1` — boolean, `true` and `false`
- `i8`, `i16`, `i32`, `i64` — signed integers
- `u8`, `u16`, `u32`, `u64` — unsigned integers. Division, `%`, comparison and `shr` work without sign
- `float` — 32-bit floating-point numbers
- `f64` — 64-bit floating-point numbers
- `string` — immutable UTF-8 bytes with a stored length; embedded NUL bytes are rejected
- `char` — one byte: `'a'`, `'\\n'`. `s[i]`, `for c in s` and `len(s)` work in bytes
- `void` — absence of value (used for functions)

### Containers and Structs

- `array<T>` — arrays
- `map<K, V>` — key-value mappings
- `struct` — user-defined structures, also generic: `[struct]Stack<T>`

A generic struct gets its type arguments from where the value goes: `Stack<i32> s = Stack()`, a `return Stack()` from a function returning `Stack<i32>`, or a field default. A regular field of type `T` may have no value and starts as the zero value of its type: `0`, `""`, an empty collection or a new struct. Each `Stack<i32>` is a separate copy, like a generic function; an operation `T` does not support is reported when that copy is checked. A generic function cannot take `Stack<T>` yet, use a method instead.

An integer converts implicitly only when every value fits: `u8` into `u16`, `i16` or `i32`, `i8` into `i64`. A signed value never becomes unsigned implicitly, and mixing `i32` with `u32` in one expression is an error, so write `->u32`. An explicit integer cast keeps the low bits: `300->u8` is 44 and `(-1)->u8` is 255. A float that does not fit the target integer type panics. An unsigned literal is at most the `i64` maximum; build larger `u64` values with an expression, such as `bnot 0->u64`.

Like in Python, numbers are copied, while objects are passed by reference. Use `copy(x)` when you need a separate shallow copy. In `@pure` functions, copies that still share nested mutable objects with an argument are rejected. Returning or wrapping borrowed mutable objects is also rejected; this check is conservative. Objects live on a garbage-collected heap, and a reference is never null.

```go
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

Map keys are integers or strings. An index out of bounds, a missing map key, an integer division by zero, or a cast from `float` that does not fit stops the program with a message, the line number and exit code 101:

```
Runtime Error: index 3 out of bounds (len 3) at line 5
```

When the error happens inside an imported module, including the standard library (`mono.*`), the line is the one in your main file that called it, not a line inside the module. Compile errors in a module name its file and the line in it.

Compile errors show the file, line and column, the line of code with the exact place underlined, and a hint when there is one:

```
error: Variable not found: cuont
  --> app.ms:4:12
  │
4 │ |   return cuont + 1
  │            ^^^^^
  = hint: did you mean 'count'?
```

Integer addition, subtraction and multiplication wrap around on overflow, so `2147483647 + 1` in `i32` is `-2147483648`. The one integer operation that stops the program is dividing the smallest value of a type by `-1`.

### Typing

|Form|Example|
|---|---|
|Explicit type|`i32 count = 0`|
|Inferred type|`name ^= "value"`|
|Constant|`const i32 limit = 10`, `final limit ^= 10`|
|Assigned once, later|`final i32 limit`, then `limit = 10` on every path before it is read|
|Cast|`value->i8`|

## Syntax

### Multi-line Strings

Each line of a multi-line string starts with `\\`. Everything after `\\` up to the end of the line is taken as is, without escapes, so quotes and backslashes need nothing special. Lines that follow each other are joined with a newline; there is no newline after the last one:

```go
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

The first line can follow `=` on the statement line, or start on the next line one level deeper. All further lines use that same indent, and each must be the very next line of the file: an empty line or a comment ends the string. A line with `)`, `,` or `]` one level shallower continues the expression after the string. Because a `\\` line runs to the end of the line, `f(\\text)` takes `text)` as the text; close the call on the next line.

### Functions

The return type goes in square brackets, and the parameter type goes before its name:

```go
[i32]sum(i32: a, i32: b)
|   return a + b

[i32]main()
|   echo("1 + 2 = " + sum(1, 2))
|   return 0
```

### Function contracts

Put `requires` and then `ensures` at the start of a named function or method, before executable statements. Each clause is an `i1` expression. The same syntax works in generic functions.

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

When the Z3 development library is installed, CMake builds the `monosafe` static library by default. Configure with `-DMS_MONOSAFE=OFF` for runtime checks alone. The compiler reports an error if verification is requested in that build.

```sh
./ms --verify tests/monosafe/proven.ms
./ms --verify run tests/monosafe/proven.ms
./ms --verify-strict --verbose --timings run tests/monosafe/modular.ms
./ms --verify --compile build/checked tests/monosafe/unsigned.ms
```

MONOSAFE builds control-flow graphs, computes reachability and data flow, then uses Z3 to check selected calls, returns, loop iterations and buffer accesses. For direct `@pure` calls it can reuse scalar postconditions over `result` and `old(...)` after a normal return. `--verify-strict` rejects possible violations and unresolved findings. `--verbose` shows individual proofs and graph statistics. A condition that always fails on a reachable modeled path stops compilation. A possible counterexample produces a warning. Unsupported expressions or solver timeouts leave the obligation unresolved. Runtime checks stay enabled in every case. The summary counts analyzed obligations per path, not program-wide coverage. See [MONOSAFE](monosafe/README.md) for analysis limits.

### Operators

|Operator|Meaning|
|---|---|
|`=`|Assignment|
|`^=`|Declaration with inferred type|
|`+ - * / %`|Arithmetic, `+` also joins strings|
|`**`|Power, binds tighter than `*` and from the right: `2 ** 3 ** 2` is `2 ** 9`. Integer power with a negative exponent panics|
|`band bor xor shl shr bnot`|Bitwise operations on integers, written as words because `\|` marks indentation. They bind tighter than comparison: `x band 1 == 0` is `(x band 1) == 0`. `shr` keeps the sign of a signed value and fills an unsigned one with zeros; shifting by a negative amount or by the type's width or more panics|
|`== != > < >= <=`|Comparison of numbers and strings|
|`and or !`|Logical operations|
|`->`|Cast|
|`\|>`|Pipe the input into a call or expression|
|`\|!>`|Run a stage for its effects and pass the original input on|

Both operators group from the left and bind more loosely than `or`. For example, `2 + 3 |> _ * _` yields 25. Use parentheses to compare the output of a call, as in `(text |> len) > 0`.

Without a placeholder, a function name, lambda or `func` value receives the input as its first argument. A call keeps its written arguments after the input.

```go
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


### Control Structures

- `if`, `else if`, `else`
- `for i in range(n)`, `for i in range(a, b)`, `for x in array`, `for key in map`
- `while ...`
- `break`, `continue`

A single simple statement can follow `:` on the same line. After an inline branch, `else` and `else if` can continue on the same line or start their own; inline and indented branches can be mixed:

```go
[i32]sign(i32: n)
|   if n < 0: return -1
|   else if n == 0: return 0
|   else: return 1

[i32]abs(i32: i)
|   if i < 0: return i * (-1) else: return i
```

An inline branch contains exactly one statement. Nested control blocks use the indented form.

### Labels

Labels go after the function declaration:

|Label|Effect|
|---|---|
|`@entry`|Marks the entry point instead of `main`|
|`@strict`|No implicit casts or type inference. Declare nonempty effects|
|`@effects(...)`|Upper bound on the effects of a function|
|`@pure`|No side effects, checked by the compiler|
|`@private`|Hidden from imports|
|`@overwrite`|Replaces an imported function on purpose|
|`@test`|A unit test, run only by `ms test`, see [Testing](#testing)|

A `@pure` function can take `func` parameters; the caller must pass a `@pure` function or a lambda. Inside it, a lambda is `@pure` too, and a local `func` can hold only a lambda, a `func` parameter or a `@pure` function. A `func` from a struct field, array or map cannot be called there, since nothing says it has no side effects. A `@pure` function and a contract can read a global constant of a scalar type, an enum or a `string`; mutable globals and constant arrays, maps and structs stay hidden there.

### Effects

The compiler infers effects on resolved calls. An explicit declaration sets an upper bound. Callers see that bound even when the current implementation uses a subset. Without a label, callers see the inferred set. Recursive calls and mutually recursive calls are solved together until the sets stop growing.

```go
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

- `@effects()` requires an empty set. `@pure` also enforces ownership and aliasing rules. The existing trusted `@pure` extern exception remains visible as `ffi` and `mem.unsafe`.
- `@effects(fs.*)` expands to the current filesystem effects. Unknown and duplicate names are errors.
- A callback name in the list stands for the effects of the argument at that call site. This also works through forwarding functions. To restrict a parameter, write `@pure func<i32, i32>: f` or `@effects(io.stdout) func<void>: f`. A bounded callback contributes its upper bound when called.
- For an indexed call through a map or array of functions, the compiler combines the effects of the possible targets across all keys. It tracks literals, indexed writes, aliases, factory returns and struct fields. A collection supplied by an unknown caller or containing an unresolved callback still contributes `unknown`. Reassignment of function values is conservative. An unresolved effect cannot satisfy a finite declaration.
- `@strict` requires a declaration for effectful functions. A missing or exceeded bound gives E0421 with a call path. E0422 identifies an incompatible callback.

| Operation | Effects |
|---|---|
| Files | `fs.read`, `fs.write`, `fs.delete` |
| Sockets | `net.read`, `net.write`, `net.listen`, `net.connect` |
| Process and environment | `proc.spawn`, `proc.kill`, `env.read`, `env.write` |
| Clock and randomness | `time.read`, `random` |
| Standard streams | `io.stdin`, `io.stdout`, `io.stderr` |
| Native operations | `mem.unsafe`, `ffi` |
| Shared state | `state.read` for mutable globals, `state.mutate` for external writes including borrowed objects |
| Concurrency | `thread.spawn`, `sync` |

An extern declaration can specify additional effects with `@effects(...)`. The compiler always counts `ffi` and recognizes selected native symbols, including socket operations. It cannot inspect arbitrary native implementations. The analysis includes both sides of branches, instantiated templates, struct defaults and global initializers at entry. It grants no permissions.

```bash
ms --effects app.ms
ms --effects-strict app.ms
ms --effects-json app.ms
ms --fix-effects app.ms
ms --verify --verbose app.ms
```

Normal compilation infers silently. `--effects` prints summaries and warns about missing declarations. `--effects-strict` requires them throughout the input file. `--effects-json` reports the function, source line, declared effects (`null` if absent) and inferred effects. Add `--verbose` to include imports. `--fix-effects` adds missing declarations in the input file, preserves explicit bounds and skips unresolved calls. MONOSAFE shows effect summaries for active functions with `--verify --verbose`.

### Generic Functions

A function can work with any type. The types are worked out from the arguments, and the compiler checks and generates a separate copy for each set of types:

```go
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

### Passing Functions

A function can be passed by name to a parameter of type `func`. Together with generic functions this is enough to write `filter`, `map` or `sort` in the language itself:

```go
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

A named function can only be passed as an argument. `push(a, x)` and `pop(a)` grow and shrink an array.

Pipes call the same functions without nesting: `xs |> arrays.filter(isEven) |> arrays.mapped(twice)`.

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

Sizes count elements and use `i32`. Only indices below `len(a)` and at least zero are valid.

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

`copyInto(dst, dstOffset, src, srcOffset, count)` copies `count` elements between arrays of the same element type. The three-argument form copies the entire source. Arguments are evaluated once, from left to right. Overlapping ranges work in either direction. Object references are shared. The operation returns `void` and leaves length and capacity unchanged.

Offsets and count are non-negative `i32` values measured in elements. Both ranges must fit within the current lengths. A zero-length copy allows an offset exactly at the end. An invalid range panics before any elements are copied. The destination must be writable. In a `@pure` function, copying from a borrowed array is allowed only when the copied elements cannot expose mutable references.

### Lambdas

A lambda is written like a function header without a name, with `->` and an expression or `:` and a block:

```go
[i32]main()
|   i32 k = 10
|   array<i32> big = filter([1, 20, 30], [i1](i32: x) -> x > k)
|   func<i32, i32> twice = [i32](i32: x) -> x * 2
|   f ^= [i32](i32: x):
|   |   echo("got " + x)
|   |   return x + 1
|   return twice(f(1))
```

A lambda captures the local variables it sees by value, at the moment it is created: changing `k` later does not change the lambda. A captured variable cannot be assigned inside the lambda, but the object it refers to can change, so `push(log, x)` on a captured array works. A lambda can be kept in a local variable declared as `func<...>` or with `^=`.

A lambda with a block can be written inside a call: the block ends where the call continues, on a line that starts with `)` or `,` at the call's indentation.

```go
array<i32> tens = arrays.mapped(a, [i32](i32: v):
|   i32 r = v * 10
|   return r
)
```

Functions and lambdas can also be stored in arrays, maps and struct fields, for example a table of handlers, and called right there: `table["k"](3)`, `list[0](x)`, `h.run(4)`. A global variable cannot hold a function.

```go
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

Functions with the same name and different parameters are separate functions. A call picks the one whose parameters fit the arguments best: an exact type, then the nearest lossless widening, then an integer to a float. An integer literal fits `i32` best and a decimal literal fits `f64`. Two equally good candidates make the call ambiguous; add `->` to choose. An overloaded function cannot be passed by name; wrap the one you need in a lambda. Generic functions and `main` cannot be overloaded. Overloads work the same across modules: an imported `show` picks among all of the module's `show` functions, also under an alias.

```go
[string]show(i32: x)
|   return "int " + x

[string]show(string: s)
|   return "str " + s

[i32]main()
|   echo(show(5))       // int 5
|   echo(show("a"))     // str a
|   return 0
```

### Errors Without Crashes

Something that can fail returns `result<T>`. The caller checks it, and the program keeps running:

```go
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

Postfix `r?` unwraps a successful result. Without a local handler, an error immediately returns the original error code and message from the enclosing function, which must return `result<U>`; `U` may differ from the unwrapped type. Prefix `?r` remains a boolean success check. The operand is evaluated once; postfix `?` binds before arithmetic and works with `result<void>` as a standalone statement.

```go
use
|> mono.core.parse

[result<i32>]sumNumbers(string: a, string: b)
|   i32 x = parse.int32(a)?
|   i32 y = parse.int32(b)?
|   return ok(x + y)
```

Use `r?->i64` for a cast after unwrapping. A nested result can be unwrapped with `r??`. Mutable values borrowed from arguments remain subject to `@pure` checks.

`parse.int32(s)` returns `result<i32>`: it accepts decimal digits with an optional leading `+` or `-`. Empty input, whitespace, trailing characters and values outside the `i32` range return errors (code 1 for syntax, 2 for range). Check `.ok` before reading `.value`.

Reading `r.value` from an error raises a runtime panic with the original message; it exits with code 101 if no panic handler catches it. A result that is never read is a compile error, write `_ ^= save()` to ignore one on purpose. Use `result<void>` and `return ok()` when there is no value. A native function in D returns the same layout with `resultOk`, `resultErr`, `resultVoidOk` and `resultVoidErr` from `mono/std/core/abi.d`.

Local handling also works in ordinary functions such as `[i32]main()`:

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

`? else expression` evaluates the result once and evaluates the replacement only on error. The replacement must fit the unwrapped type; use parentheses to delimit it inside a larger expression. `result<void>` has no replacement value. `? else: statements` binds the original error as `error` (`result<void>`, read-only `.ok`, `.code`, `.error`) and must end in `return`, `break` or `continue`; semicolons separate statements in this inline handler. Its binding is scoped to the handler. The action form consumes the remainder of the line and should be used as the final expression of a statement.

Within an `attempt`, bare `?` sends an error to the nearest enclosing `else name` handler in the **same function**. Called functions still propagate their results through their own return values. An `attempt` needs at least one of `else name`, `panic name` or `finally`. Each can appear once. A failure inside a handler targets an outer handler. Each block has its own scope. Declare resources before `attempt` to use them in `finally`.

`finally` comes last and takes no binding. It runs once after the body and any selected handler, including on `return`, `break`, `continue`, a propagated `?` error or a controlled panic. Nested blocks clean up from the inside out. A loop entirely inside the body can break or continue without leaving the attempt.

The return expression is evaluated before cleanup. When cleanup finishes normally, the pending exit resumes. **A new exit from `finally` replaces the pending one**, so a `return` there can suppress a panic. Errors and panics escaping cleanup go to the enclosing scope.

`panic info` catches controlled runtime failures, including those in deeper calls: integer division by zero/overflow, invalid numeric casts, array/string bounds, empty `pop`, missing map keys, map mutation during iteration, stack overflow, erroneous `.value` access, and checked standard-library string operations. It binds an immutable `panic_info` snapshot with `.message` and `.line` (0 if unknown). `? else` handles returned result errors only: a panic while evaluating the operand or replacement still goes to a surrounding panic handler. Side effects are not rolled back. OOM and arbitrary native crashes remain fatal. Fatal failures bypass `finally`. Closing files and releasing locks require explicit cleanup.

The compiler passes an explicit hidden `MsPanicContext*` through language calls, including methods, constructors and `func<>` calls; ordinary values keep their existing layouts. After a failed call, the compiler checks the channel before using its return value. Each program invocation owns its context; there is no global error flag. Language function symbols are internal to the compiled module, so their private calling convention cannot override C runtime functions with the same name.

Native functions opt in with `panic_context = true` in `mono.toml` and accept a final `MsPanicContext*` argument, in addition to their declared language arguments. They report a controlled failure with `ms_raise(message, line, context)` and **return immediately**. They must also propagate failures from their own helpers before using any placeholder return value. `ms_raise` copies the message into a language string. A native function without this contract remains an ordinary C call; calling `ms_panic` still exits. Rebuild executables and native libraries after this calling-convention change; an old binary is not compatible with the updated checked standard-library entry points.

Native string returns must use `newString(length)`, `stringFromBytes(data, length)` or `stringFromCString(text)` from the same ABI module. Strings still pass a C-compatible data pointer, but now carry a `u64` byte length immediately before it. Do not return raw C/D literals or `malloc` buffers as language strings. `resultErr` copies native error messages into this format. Rebuild native extensions and executables against the updated runtime.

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

An extern declaration may end with `@pure`. It is a promise from the author, which the compiler does not check: the C function has no side effects and touches only memory reachable from its arguments. A `@pure` function may contain `unsafe` blocks. Inside them it can call only `@pure` extern functions, `store` and `callback` are rejected, and `data`/`addr` cannot point into an array or record the function was given. Only its own local storage can be written:

```ms
[extern]c("c")
|   [ptr<char>]strchr(cstr: text, i32: ch) @pure

[i32]find(string: text, char: ch) @pure
|   unsafe
|   |   ptr<char> hit = c.strchr(text, ch->i32)
|   |   if ptrNull(hit): return -1
|   |   return (hit - data(text))->i32
```

`comptime if target.os == "linux"` and `comptime if target.os != "windows"` select indented source lines before parsing and resolving imports. Use separate conditions for each branch. The target is the host running the compiler unless `--target linux` or `--target windows` is given. For now `--target` with another OS only checks the program, so the branches for every platform can be type-checked on one machine; running and building still need that OS. In the test suite, `// target: windows` does the same for a test.

JIT and REPL load `libNAME.so` on Linux (with special handling for libc and libm) or `NAME.dll` on Windows. Native builds add `-lNAME` to the linker command, so the corresponding development or import library must be available. Use plain library names and exact symbol names. All libraries share one symbol namespace.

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
|---|---|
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

### Tasks

`spawn(f)` runs a function without parameters in a new OS thread and returns a `task<T>` right away. `wait(t)` blocks until the task ends and gives a `result<T>`: the value, or `err` with the panic message if the task panicked. A panic in a task never stops the program, and a task can be waited on any number of times.

```go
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

A program that never calls `spawn` allocates exactly as before; the first `spawn` switches the allocator to Boehm's per-thread lists. When `main` returns, unfinished tasks are stopped with the process.

A channel `chan<T>` passes values between tasks. `chan(n)` creates one with room for `n` values; like `ok()`, it takes its type from where it is stored, so declare the variable as `chan<T>`. `send(c, x)` waits while the channel is full, `recv(c)` waits for a value, and `close(c)` says no more values will come. `for x in c` reads until the channel is closed and empty:

```go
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

Values left in a closed channel can still be received. Sending to a closed channel, receiving from a closed empty one, closing twice and `chan(0)` are panics, which `attempt` can catch. If every task waits on a channel that nobody will use, the program hangs; there is no deadlock detection.

Threads never share a mutable object, so there are no data races and no locks:

- **Copies at the boundary.** Arrays, maps and structs captured by a `spawn` lambda or passed to `send` are copied with everything inside them. Strings are immutable and shared as they are; channels and tasks are shared on purpose.
- **No globals in tasks.** Code a task runs, including every function it calls, cannot read or write a mutable global; constants and enum values are fine. The compiler names the global and the function that uses it.
- **`spawn` takes a lambda or a function name**, not a `func` variable: what a `func` value captured cannot be copied.

```go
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

A lambda captures every local it can see, so `spawn` copies all of them, used or not; keep big data out of the function that spawns, or pass it through a channel. Objects that reference themselves in a loop cannot be copied yet. `func` and `result` values are passed as they are, so objects inside them stay shared.

### Structs

```go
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

Inside a method, `self` is the object. A constant object can only call `@pure` methods, and a `@pure` method cannot change `self`.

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

```go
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

An enum can also live inside a namespace; it is the only declaration allowed there. Inside the namespace it has its short name, outside only the full one:

```go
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


### Command-line Arguments

`os.args()` from `mono.core.os` returns the arguments without the program name. Everything after the file in `ms run` belongs to the program, the same as for a built executable; compiler flags go before the file.

```go
use
|> mono.core.os

[i32]main()
|   for a in os.args()          // ./ms run app.ms first second   or   ./app first second
|   |   echo(a)
|   return 0
```

### Modules

Import a whole module, a single function or a function under an alias. Functions can stay `@private`, and replacing an imported function has to be intentional:

```go
use
|> http_server
|> math -> sqrt
|> math -> pow : power

[i32]helper() @overwrite    // without @overwrite, a name clash is a compile error
|   return 100
```

The same imports fit on one line, separated by commas: `use mono.core.bytes, mono.core.math -> math.sqrt`. Both forms can be mixed in one file.

A function inside a namespace is imported by its full name and is then called by its short name or by its alias: `use mono.core.strings -> strings.reverse : rev` gives `rev("abc")`. Its private helpers keep working, since the module is compiled whole and `->` only chooses which names you see. An alias renames one function, never a whole module. Generic functions cannot be imported by name yet.

### Testing

A function marked `@test` is a unit test. It lives next to the code it checks and sees the module's `@private` functions. `ms run` and `ms --compile` leave tests out, and `ms test` runs them instead of `main`:

```go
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

```
$ ms test half.ms
  ok    half_of_ten
  ok    odd_is_an_error

2 passed, 0 failed
```

A test is a top-level function without parameters that returns `void` or `result<void>`. It cannot be generic, a method, a local function or `@entry`, and ordinary code cannot call it. A test fails on any panic, including a failed assertion, or when it returns an error, for example through `?`. Tests run in declaration order in one process, and the remaining tests still run after a failure. Global variables are initialized once before the first test. `ms test` exits with code 1 if any test failed; a program run with `ms test` does not need `main`. A larger example with a table-driven test and `assert_panics` is in [unit_tests.ms](tests/frontend/examples/unit_tests.ms).

`mono.tests` provides the assertions, written in MONOSCRIPT on top of `panic`:

|Function|Fails when|
|---|---|
|`assert(cond)`, `assert(cond, msg)`|`cond` is false|
|`assert_eq(got, want)`|the values differ, the message shows both|
|`assert_err(r)`|the result is not an error|
|`assert_panics(f)`|calling `f` does not panic|
|`fail(msg)`|always|

The line in a failed assertion's message points into `mono.tests`, not at the test; runtime panics such as an out-of-bounds index report their own line. Tests share the global state of one process: a panic does not undo side effects, so a test that changes a global or a file can affect the tests after it. `ms test` runs every `@test` of the program, including tests in imported modules.

### Standard library modules

Import a core module with `use` and call its functions through its namespace. Existing global calls still work. For new code, use the following names.

| Import | Calls |
|---|---|
| `mono.core.fs` | `fs.readFile`, `fs.writeFile`, `fs.appendFile` |
| `mono.core.parse` | `parse.int32` (formerly `toInt`) |
| `mono.core.strings` | `strings.trim` (formerly `strim`), `strings.indexOf` (`strfind`), `strings.concat` (`scat`) |

The remaining string functions keep their names under `strings` — `substr`, `startsWith`, `endsWith`, `count`, `isNumeric`, `isSpace`, `split`, `reverse`, `lower`, `upper` and `toArray`. Offsets and lengths are in bytes. Reversing bytes can break UTF-8. Case conversion only handles ASCII.

```ms
use
|> mono.core.strings
|> mono.core.parse

[i32]main()
|   string text = strings.trim(" 8080 ")
|   i32 port = parse.int32(text)? else 80
|   echo(cstr(port))
|   return 0
```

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

`append` accepts a string or an `array<char>` and copies its bytes. `appendLine()` writes a single LF, and `appendLine(text)` writes the text followed by LF. `build()` copies the current content into an independent string and panics if the buffer contains a NUL byte. `clear()` resets the length and keeps the allocated storage.

### Paths

Import `mono.core.path` for lexical operations. These functions never query the filesystem or resolve symlinks. Linux uses `/` and Windows accepts both slash styles. `path.SEPARATOR` is the native directory separator and `path.PATH_SEPARATOR` separates entries in a search path.

| Call | Result |
|---|---|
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

All operations return `result<T>`. Paths use UTF-8 on Windows and native filename bytes on Linux. Directory order is unspecified.

| Call | Success value and behavior |
|---|---|
| `fs.readFile(p)`, `fs.readBytes(p)` | Whole file as `string` or `bytes`. Text rejects NUL. |
| `fs.writeFile(p, text)`, `fs.writeBytes(p, data)` | `void`. Create or truncate. |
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

`mono.net.tcp` and `mono.net.udp` use blocking IPv4 sockets. The system resolver supplies the first IPv4 address for a hostname. Ports are i32 values from 0 through 65535. Bind to port 0 to request an available port. Operations return `result<T>`. Close each stream, listener and UDP socket explicitly, including on error paths. The GC does not close sockets.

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
|---|---|
| `tcp.listen(host, port)`, `listener.accept()` | A `TcpListener` and a connected `TcpStream`, respectively |
| `tcp.connect(host, port)` | A connected `TcpStream` |
| `stream.write(text)`, `stream.write(buffer)` | Writes a string or all bytes of an `array<u8>`, looping over partial sends |
| `stream.read(buffer)` | Number of bytes read into an existing `array<u8>`. Zero with a nonempty buffer means EOF |
| `stream.readText()` | One chunk of up to 4096 bytes, empty at EOF. Use binary reads for embedded NULs or protocol framing |
| `udp.bind(host, port)` | A `UdpSocket` |
| `socket.sendTo(host, port, buffer)` | Sends one datagram from an `array<u8>` |
| `socket.receive()` | A `UdpPacket` with `data` and `peer`. Reply with `socket.sendTo(packet.peer, buffer)` |
| `listener.localPort()`, `socket.localPort()` | Assigned local port |
| `close()` | Releases the handle. Repeated calls on the same wrapper are allowed |

TCP reads can split or combine messages. There are no timeouts, TLS or automatic retries across resolved addresses in this API.

### JSON

`mono.json` parses and writes JSON without a dynamic type: every value is a `json.Value` with a `kind` (`json.Kind.Null`, `Bool`, `Int`, `Float`, `String`, `Array`, `Object`). Accessors return `result`, so a missing key or a wrong type is an error you can handle or pass on with `?`:

```go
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

|Function|Result|
|---|---|
|`json.parse(text)`, `json.parseWith(text, maxDepth)`|`result<json.Value>`; error 1 is syntax, 2 is nesting deeper than the limit (512 by default), 3 is a number outside `f64`. The message starts with `json: line L, column C:`|
|`json.stringify(v)`, `json.pretty(v, indent)`|compact or indented text; NaN and infinity are written as `null`|
|`json.nullValue()`, `boolValue`, `intValue`, `floatValue`, `stringValue`, `arrayValue()`, `objectValue()`|a new value|
|`v.get(key)`, `v.at(i)`|`result<json.Value>`|
|`v.asString()`, `asBool()`, `asInt()`, `asFloat()`|`result` of the value; `asInt` also takes a float without a fractional part|
|`v.put(key, x)`, `v.add(x)`, `v.removeKey(key)`|change an object or an array; a wrong kind panics|
|`v.len()`, `v.hasKey(key)`, `v.isNull()`, `v.typeName()`|information about the value|

An integer without `.` or an exponent that fits `i64` is `Int`, any other number is `Float`. Object fields keep their order in `v.keys` and `v.items`; a repeated key keeps the last value. Strings are UTF-8, `\u` escapes and surrogate pairs are decoded, and `\u0000` is an error because strings cannot hold a NUL byte.
