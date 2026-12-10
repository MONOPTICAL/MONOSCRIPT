// Целые числа в склейке из 3 и более частей печатаются в ячейку на стеке (ms_fmt_long/ms_fmt_ulong)
// expect-output: [0|-1|7]
// expect-output: i32: -2147483648 2147483647
// expect-output: i64: -9223372036854775808 9223372036854775807
// expect-output: u: 18446744073709551615 200 65535
// expect-output: 1-2-3-4-5
// expect-output: 9-8-7
// expect-output: c=A b=true f=2.5
// expect-output: 2: -42
// expect-output: 123
// expect-output: -9223372036854775808
[i32]next(array<i32>: log, i32: n)
|   push(log, n)
|   return n

[i32]main()
|   i32 z = 0
|   echo("[" + z + "|" + (z - 1) + "|" + 7 + "]")
|
|   i32 lo = -2147483647 - 1
|   i32 hi = 2147483647
|   echo("i32: " + lo + " " + hi)
|
|   i64 big = 9223372036854775807
|   i64 small = -big - 1
|   echo("i64: " + small + " " + big)
|
|   u64 umax = bnot 0->u64
|   u8 b = 200
|   u16 w = 65535
|   echo("u: " + umax + " " + b + " " + w)
|
|   echo("" + 1 + "-" + 2 + "-" + 3 + "-" + 4 + "-" + 5)
|
|   array<i32> log = []
|   echo("" + next(log, 9) + "-" + next(log, 8) + "-" + next(log, 7))
|   if log[0] != 9 or log[2] != 7: echo("wrong order")
|
|   echo("c=" + 'A' + " b=" + (1 < 2) + " f=" + 2.5)
|
|   string last = ""
|   for i in range(3)
|   |   last = "" + i + ": " + (-42)
|   echo(last)
|
|   echo("" + 123)
|   echo("" + small)
|   return 0
