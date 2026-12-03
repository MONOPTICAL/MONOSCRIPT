[namespace]math
|   const f64 PI = 3.141592653589793
|   const f64 E = 2.718281828459045
|
|   [i32]abs(i32: x) @pure
|   |   if x == (-2147483647 - 1)
|   |   |   panic("abs: i32 overflow")
|   |   if x < 0: return -x
|   |   return x
|
|   [i64]abs(i64: x) @pure
|   |   if x == (-9223372036854775807 - 1)
|   |   |   panic("abs: i64 overflow")
|   |   if x < 0: return -x
|   |   return x
|
|   [f64]abs(f64: x) @pure
|   |   if x == 0.0: return 0.0 // -0.0 тоже даёт 0.0
|   |   if x < 0.0: return -x
|   |   return x
|
|   // Отрицательное основание с дробной степенью даёт nan, как в C
|   [f64]pow(f64: base, f64: exponent) @pure
|   |   return base ** exponent
|
|   [f64]sqrt(f64: x) @pure
|   |   return ms_math_sqrt(x)
|
|   [f64]floor(f64: x) @pure
|   |   return ms_math_floor(x)
|
|   [f64]ceil(f64: x) @pure
|   |   return ms_math_ceil(x)
|
|   // Половина округляется от нуля: 2.5 -> 3, -2.5 -> -3
|   [f64]round(f64: x) @pure
|   |   return ms_math_round(x)
|
|   [T]clamp<T>(T: x, T: lo, T: hi) @pure
|   |   if lo > hi
|   |   |   panic("clamp: lo > hi")
|   |   if x < lo: return lo
|   |   if x > hi: return hi
|   |   return x
|
|   [f64]sin(f64: radians) @pure
|   |   return ms_math_sin(radians)
|
|   [f64]cos(f64: radians) @pure
|   |   return ms_math_cos(radians)
|
|   [f64]tan(f64: radians) @pure
|   |   return ms_math_tan(radians)
|
|   [i1]isNaN(f64: x) @pure
|   |   return x != x
|
|   // Результат всегда неотрицательный, gcd(0, 0) = 0
|   [i64]gcd(i64: a, i64: b) @pure
|   |   while b != 0
|   |   |   i64 remainder = a % b
|   |   |   a = b
|   |   |   b = remainder
|   |   return abs(a)
|
|   [i64]lcm(i64: a, i64: b) @pure
|   |   if a == 0 or b == 0: return 0
|   |   i64 x = abs(a)
|   |   i64 y = abs(b)
|   |   i64 quotient = x / gcd(x, y)
|   |   if quotient > 9223372036854775807 / y
|   |   |   panic("lcm: i64 overflow")
|   |   return quotient * y
