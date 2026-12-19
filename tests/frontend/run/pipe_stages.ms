// expect-output: input
// expect-output: argument
// expect-output: tap
// expect-output: ok
use mono.tests, mono.core.strings, mono.core.parse

[i32]mark(string: label, i32: n)
|   echo(label)
|   return n

[i32]difference(i32: a, i32: b)
|   return a - b

[i32]doubleIt(i32: n) @pure
|   return n |> _ + _

[result<string>]checked(string: s)
|   return ok(s |!> parse.int32()?)

[i32]main()
|   i32 n = mark("input", 3) |> difference(mark("argument", 20), _ + _)
|   assert_eq(n, 14)
|   assert_eq(3|!>doubleIt|>_+1, 4)
|   assert_eq(3 |> difference(10, _), 7)
|   f64 decimal = 7 |> _->f64
|   assert(decimal == 7.0)
|   assert_eq(2 + 3 |> _ * _, 25)
|   assert_eq(3 |> _ + (4 |> _ * _) + _, 22)
|   assert_eq(6 |> (_ + 1 |> doubleIt), 14)
|   assert(21 |> _ >= 18 and _ < 100)
|   assert(false or true |> _)
|   assert_eq(4 |> _->i64 |> _ + 2, 6->i64)
|   assert_eq("7" |> parse.int32? else 5 |> doubleIt, 14)
|   assert_eq("no" |> parse.int32? else 5 |> doubleIt, 10)
|   assert_eq(checked("007")? else "bad", "007")
|   assert_eq(checked("no")? else "bad", "bad")
|   string out = StringBuilder()
|   |   |!> .append("ta")
|   |   |!> .append("p")
|   |   |> .build()
|   |   |!> echo()
|   |   |> strings.upper
|   assert_eq(out, "TAP")
|   array<i32> xs = [1, 2]
|   xs[0] = n |> _ - 1
|   assert_eq(xs |> _[0] + _[1], 15)
|   assert_eq(3 |!> doubleIt |> doubleIt, 6)
|   assert_eq(4 |> [i32](i32: x) -> x + 1 |> doubleIt, 10)
|   echo("ok")
|   return 0
