// expect-output: -1 65535 44
// expect-output: 255 -1 true
// expect-output: 44 -1 65531
// expect-output: 8 64 1 0
// expect-output: 20 20
// expect-output: 97 b 1 7 0.5 5.0
// expect-output: 10000000000 1410065408
// expect-output: key
// expect-output: -2.0
// x->T внутри выражения это значение типа T, что бы ни стояло снаружи. Все пары типов перебирает tests/casts.py
[struct]Box
|   u8 small = 300->u8
|   i16 n = -5

u16 wide = 65535
i32 top = (wide->i16)->i32

[i32]pick(i64: x)
|   return 64

[i32]pick(u8: x)
|   return 8

[i32]half(i32: x)
|   return x / 2

[string]text<T>(T: x)
|   return "" + x

[i32]main()
|   u16 w = 65535
|   echo("" + (w->i16) + " " + ((w->i16)->u16) + " " + (300->u8))
|   i8 low = -1
|   echo(text(low->u8) + " " + cstr(w->i8) + " " + (300->i1))
|   Box b = Box()
|   echo("" + b.small + " " + top + " " + (b.n->u16))
|   i32 big = 511
|   echo("" + pick(big->u8) + " " + pick(big->i64) + " " + -(w->i16) + " " + (bnot (w->u8)))
|   array<i32> a = [10, 20, 30]
|   echo("" + a[257->u8] + " " + a[(big->i1)->i32])
|   echo("" + ('a'->i32) + " " + (('a'->i32) + 1)->char + " " + ((true)->i32) + " " + (7.9->i32) + " " + ((1 / 2)->f64) + " " + (5->f64))
|   echo("" + ((100000 * 100000)->i64) + " " + ((100000 * 100000)->i32))
|   map<i32, string> m = {-1: "key"}
|   echo(m[(w->i16)->i32])
|   f64 sum = (w->i16)->f64
|   sum += w->i8
|   echo("" + sum)
|   return 0
