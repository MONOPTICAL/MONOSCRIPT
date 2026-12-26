// expect-output: fixed ok
use mono.core.parse, mono.core.math, mono.fmt, mono.tests

[void]fixed(f64: x, i32: precision, string: want)
|   assert_eq(fmt.fixed(x, precision), want)

[i32]main()
|   // Ровно половина идёт к чётной цифре, остальное к ближайшей по точному двоичному значению
|   fixed(0.5, 0, "0")
|   fixed(1.5, 0, "2")
|   fixed(2.5, 0, "2")
|   fixed(-2.5, 0, "-2")
|   fixed(0.125, 2, "0.12")
|   fixed(0.375, 2, "0.38")
|   fixed(1.005, 2, "1.00")
|   fixed(9.995, 2, "9.99")
|   fixed(999.999, 2, "1000.00")
|   fixed(1.0, 3, "1.000")
|   fixed(7, 1, "7.0")
|   fixed(-0.0, 1, "-0.0")
|   fixed(-0.001, 2, "-0.00")
|   fixed(0.1, 20, "0.10000000000000000555")
|   float single = 0.1
|   fixed(single, 20, "0.10000000149011611938")
|   fixed(parse.float64("1e23").value, 0, "99999999999999991611392")
|   fixed(math.INF, 3, "inf")
|   fixed(-math.INF, 0, "-inf")
|   fixed(math.NAN, 2, "nan")
|   fixed(-math.NAN, 2, "nan")
|   // Самая длинная запись: знак, 309 цифр, точка и 1074 знака
|   assert_eq(len(fmt.fixed(parse.float64("-1.7976931348623157e308").value, 1074)), 1385)
|   f64 tiny = parse.float64("5e-324").value
|   assert(parse.float64(fmt.fixed(tiny, 1074)).value == tiny, "smallest f64")
|   assert_eq(fmt.fixed(tiny, 10), "0.0000000000")
|   assert_panics([void]() -> echo(fmt.fixed(1.0, -1)))
|   assert_panics([void]() -> echo(fmt.fixed(1.0, 1075)))
|   assert_panics([void]() -> echo(fmt.int(1, 1)))
|   assert_panics([void]() -> echo(fmt.uint(1, 37)))
|   assert_panics([void]() -> echo(fmt.uint(1, 0)))
|   echo("fixed ok")
|   return 0
