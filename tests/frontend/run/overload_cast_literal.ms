// expect-output: i64 u64 u32 i64 u64
// expect-output: float f64 float f64
// expect-output: i32 i32 i32 f64
// expect-output: i64 i64 f64 i64
// expect-output: u64 i64
// expect-output: i64,u32
// expect-output: method u64
// Явный каст у литерала выбирает перегрузку ровно своего типа. Литерал без каста не идёт в тип, где не помещается
[string]f(i64: x)
|   return "i64"

[string]f(u64: x)
|   return "u64"

[string]f(u32: x)
|   return "u32"

[string]real(float: x)
|   return "float"

[string]real(f64: x)
|   return "f64"

[string]plain(i32: x)
|   return "i32"

[string]plain(i64: x)
|   return "i64"

[string]plain(f64: x)
|   return "f64"

[string]sign(i64: x)
|   return "i64"

[string]sign(u64: x)
|   return "u64"

[string]two(i64: a, u32: b)
|   return "i64,u32"

[string]two(u64: a, i32: b)
|   return "u64,i32"

[string]narrow(i32: x)
|   return "i32"

[string]narrow(f64: x)
|   return "f64"

[struct]Box
|   [string]put(i64: x)
|   |   return "method i64"
|   [string]put(u64: x)
|   |   return "method u64"

[i32]main()
|   echo(f(1->i64) + " " + f(1->u64) + " " + f(1->u32) + " " + f((-1)->i64) + " " + f((1 + 2)->u64))
|   echo(real(0.5->float) + " " + real(0.5->f64) + " " + real(2->float) + " " + real(0.5))
|   echo(plain(5) + " " + plain(-5) + " " + plain(2147483647) + " " + plain(0.5))
|   echo(plain(2147483648) + " " + plain(-2147483649) + " " + narrow(5000000000) + " " + plain(5->i64))
|   echo(sign(7->u64) + " " + sign(-7))
|   echo(two(1->i64, 2->u32))
|   Box box = Box()
|   echo(box.put(1->u64))
|   return 0
