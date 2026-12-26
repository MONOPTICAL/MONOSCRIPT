// expect-output: i1 i8 i16 i16 i64
// expect-output: 10000 -200 1099511627776
// expect-output: 10000 1000000000000
// expect-output: 10007 10200
// expect-output: 255 4294967295 -128 -9223372036854775808 18446744073709551614
// expect-output: 10000.5 1000000
// Тип выбирается по результату, а не по самим литералам: 100 * 100 это i16, а x ^= 1 по-прежнему i1
[T]same<T>(T: x)
|   return x

[i32]main()
|   a ^= 1
|   b ^= 1 + 1
|   c ^= 100 * 100
|   d ^= -100 - 100
|   e ^= 1 shl 40
|   echo(typeof(a) + " " + typeof(b) + " " + typeof(c) + " " + typeof(d) + " " + typeof(e))
|   echo(c + " " + d + " " + e)
|   echo(cstr(same(100 * 100)) + " " + 1000000 * 1000000)
|   i8 small = 7
|   f ^= small + 100 * 100
|   u8 s = 200
|   g ^= s + 100 * 100
|   echo(f + " " + g)
|   u8 top = 254 + 1
|   u32 all = 4294967294 + 1
|   i8 low = -127 - 1
|   i64 lowest = -9223372036854775807 - 1
|   u64 big = 9223372036854775807 * 2
|   echo(top + " " + all + " " + low + " " + lowest + " " + big)
|   f64 half = 0.5
|   array<i32> list = [1000 * 1000]
|   echo(cstr(half + 100 * 100) + " " + list[0])
|   return 0
