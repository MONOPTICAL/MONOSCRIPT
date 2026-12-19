// expect-output: 7
// expect-output: 11
// expect-output: int 5
// expect-output: str a
// expect-output: 4
// expect-output: 2
// expect-output: 60
// expect-output: 8080
// expect-output: 80
// expect-output: 41
// expect-output: hi
use
|> mono.core.strings
|> mono.core.arrays
|> mono.core.parse

[i32]add(i32: a, i32: b)
|   return a + b

[i32]twice(i32: x) @pure
|   return x * 2

[i32]inc(i32: x) @pure
|   return x + 1

[string]show(i32: x)
|   return "int " + x

[string]show(string: s)
|   return "str " + s

[i32]apply(func: f(i32: x) -> i32, i32: v)
|   return v |> f

[i32]purePipe(i32: x) @pure
|   return x |> twice |> inc

[i32]main()
|   echo(cstr(3 |> add(4)))
|   echo(cstr(5 |> twice |> inc |> add(0)))
|   echo(5 |> show)
|   echo("a" |> show)
|   echo(cstr(3 |> [i32](i32: n) -> n + 1))
|   func<i32, i32> f = twice
|   echo(cstr(1 |> f))
|   array<i32> xs = [1, 2, 3, 4]
|   array<i32> even = xs |> arrays.filter([i1](i32: n) -> n % 2 == 0) |> arrays.mapped([i32](i32: n) -> n * 10)
|   echo(cstr(even[0] + even[1]))
|   echo(cstr(" 8080 " |> strings.trim |> parse.int32? else 80))
|   echo(cstr("nope" |> parse.int32? else 80))
|   echo(cstr(purePipe(20)))
|   echo("  hi  " |> strings.trim)
|   return 0
