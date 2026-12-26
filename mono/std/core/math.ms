// Numbers: rounding, powers, trigonometry and integer arithmetic with overflow checks. Angles are in radians
[namespace]math
|   const f64 PI = 3.141592653589793
|   const f64 E = 2.718281828459045
|   const f64 TAU = 6.283185307179586
|   const f64 INF = 1.0 / 0.0
|   const f64 NAN = 0.0 / 0.0
|   const i64 I64_MAX = 9223372036854775807
|   const i64 I64_MIN = -9223372036854775807 - 1
|   const i32 I32_MAX = 2147483647
|   const i32 I32_MIN = -2147483647 - 1
|
|   // The absolute value. The smallest i32 has no positive pair and panics
|   [i32]abs(i32: x) @pure
|   |   if x == (-2147483647 - 1)
|   |   |   panic("abs: i32 overflow")
|   |   if x < 0: return -x
|   |   return x
|
|   // The absolute value. The smallest i64 has no positive pair and panics
|   [i64]abs(i64: x) @pure
|   |   if x == (-9223372036854775807 - 1)
|   |   |   panic("abs: i64 overflow")
|   |   if x < 0: return -x
|   |   return x
|
|   // The absolute value. -0.0 gives 0.0, nan stays nan
|   [f64]abs(f64: x) @pure
|   |   if x == 0.0: return 0.0 // -0.0 тоже даёт 0.0
|   |   if x < 0.0: return -x
|   |   return x
|
|   // base to the power of exponent. A negative base with a fractional exponent gives nan, as in C
|   [f64]pow(f64: base, f64: exponent) @pure
|   |   return base ** exponent
|
|   // The square root, nan for a negative number
|   [f64]sqrt(f64: x) @pure
|   |   return ms_math_sqrt(x)
|
|   // The largest whole number not above x: -2.5 gives -3.0
|   [f64]floor(f64: x) @pure
|   |   return ms_math_floor(x)
|
|   // The smallest whole number not below x: -2.5 gives -2.0
|   [f64]ceil(f64: x) @pure
|   |   return ms_math_ceil(x)
|
|   // The nearest whole number, halves go away from zero: 2.5 gives 3.0, -2.5 gives -3.0. See also roundEven
|   [f64]round(f64: x) @pure
|   |   return ms_math_round(x)
|
|   // x limited to the range from lo to hi. lo greater than hi panics
|   [T]clamp<T>(T: x, T: lo, T: hi) @pure
|   |   if lo > hi
|   |   |   panic("clamp: lo > hi")
|   |   if x < lo: return lo
|   |   if x > hi: return hi
|   |   return x
|
|   // The sine of an angle in radians
|   [f64]sin(f64: radians) @pure
|   |   return ms_math_sin(radians)
|
|   // The cosine of an angle in radians
|   [f64]cos(f64: radians) @pure
|   |   return ms_math_cos(radians)
|
|   // The tangent of an angle in radians
|   [f64]tan(f64: radians) @pure
|   |   return ms_math_tan(radians)
|
|   // Whether x is nan. nan is not equal even to itself, so == cannot find it
|   [i1]isNaN(f64: x) @pure
|   |   return x != x
|
|   // The greatest common divisor, never negative. gcd(0, 0) is 0
|   [i64]gcd(i64: a, i64: b) @pure
|   |   while b != 0
|   |   |   i64 remainder = a % b
|   |   |   a = b
|   |   |   b = remainder
|   |   return abs(a)
|
|   // The least common multiple, never negative, 0 if one of the numbers is 0. Overflow of i64 panics
|   [i64]lcm(i64: a, i64: b) @pure
|   |   if a == 0 or b == 0: return 0
|   |   i64 x = abs(a)
|   |   i64 y = abs(b)
|   |   i64 quotient = x / gcd(x, y)
|   |   if quotient > 9223372036854775807 / y
|   |   |   panic("lcm: i64 overflow")
|   |   return quotient * y
|
|   // Drops the fraction: 2.7 gives 2.0, -2.7 gives -2.0
|   [f64]trunc(f64: x) @pure
|   |   return ms_math_trunc(x)
|
|   // The remainder of x / y with the sign of x, as in C: fmod(-7.5, 2.0) is -1.5
|   [f64]fmod(f64: x, f64: y) @pure
|   |   return ms_math_fmod(x, y)
|
|   // The cube root, negative numbers included
|   [f64]cbrt(f64: x) @pure
|   |   return ms_math_cbrt(x)
|
|   // sqrt(x * x + y * y) without overflow on the way: the length of the vector (x, y)
|   [f64]hypot(f64: x, f64: y) @pure
|   |   return ms_math_hypot(x, y)
|
|   // e to the power of x
|   [f64]exp(f64: x) @pure
|   |   return ms_math_exp(x)
|
|   // The natural logarithm. log(0) is -math.INF, a negative number gives nan
|   [f64]log(f64: x) @pure
|   |   return ms_math_log(x)
|
|   // The logarithm to base 2. Zero and negative numbers behave as in log
|   [f64]log2(f64: x) @pure
|   |   return ms_math_log2(x)
|
|   // The logarithm to base 10. Zero and negative numbers behave as in log
|   [f64]log10(f64: x) @pure
|   |   return ms_math_log10(x)
|
|   // The arcsine in radians, nan outside [-1, 1]
|   [f64]asin(f64: x) @pure
|   |   return ms_math_asin(x)
|
|   // The arccosine in radians, nan outside [-1, 1]
|   [f64]acos(f64: x) @pure
|   |   return ms_math_acos(x)
|
|   // The arctangent in radians, from -PI/2 to PI/2
|   [f64]atan(f64: x) @pure
|   |   return ms_math_atan(x)
|
|   // The angle of the point (x, y) in radians, from -math.PI to math.PI. Note that y comes first
|   [f64]atan2(f64: y, f64: x) @pure
|   |   return ms_math_atan2(y, x)
|
|   // The hyperbolic sine
|   [f64]sinh(f64: x) @pure
|   |   return ms_math_sinh(x)
|
|   // The hyperbolic cosine
|   [f64]cosh(f64: x) @pure
|   |   return ms_math_cosh(x)
|
|   // The hyperbolic tangent
|   [f64]tanh(f64: x) @pure
|   |   return ms_math_tanh(x)
|
|   // Converts degrees to radians
|   [f64]toRadians(f64: degrees) @pure
|   |   return degrees * math.PI / 180.0
|
|   // Converts radians to degrees
|   [f64]toDegrees(f64: radians) @pure
|   |   return radians * 180.0 / math.PI
|
|   // A point between a and b: a for t = 0, b for t = 1. t outside [0, 1] goes beyond them
|   [f64]lerp(f64: a, f64: b, f64: t) @pure
|   |   return a + (b - a) * t
|
|   // The smaller of two values. If they are equal, a
|   [T]min<T>(T: a, T: b) @pure
|   |   if b < a: return b
|   |   return a
|
|   // The larger of two values. If they are equal, a
|   [T]max<T>(T: a, T: b) @pure
|   |   if b > a: return b
|   |   return a
|
|   // -1, 0 or 1
|   [i32]sign(i64: x) @pure
|   |   if x < 0: return -1
|   |   if x > 0: return 1
|   |   return 0
|
|   // -1.0, 0.0 or 1.0. nan stays nan
|   [f64]sign(f64: x) @pure
|   |   if x < 0.0: return -1.0
|   |   if x > 0.0: return 1.0
|   |   return x
|
|   // Whether x is plus or minus infinity
|   [i1]isInf(f64: x) @pure
|   |   return x == math.INF or x == -math.INF
|
|   // Whether x is an ordinary number: not nan and not infinity
|   [i1]isFinite(f64: x) @pure
|   |   return x == x and !isInf(x)
|
|   // base to a whole power, computed in integers. A negative exponent or overflow of i64 panics, see checkedPow
|   [i64]ipow(i64: base, i64: exponent) @pure
|   |   if exponent < 0
|   |   |   panic("ipow: negative exponent")
|   |   result<i64> r = checkedPow(base, exponent)
|   |   if !r.ok
|   |   |   panic("ipow: i64 overflow")
|   |   return r.value
|
|   // a + b, or an error with code 1 if the sum does not fit in i64. For other integer types use tryAdd
|   [result<i64>]checkedAdd(i64: a, i64: b) @pure
|   |   if b > 0 and a > math.I64_MAX - b: return err(1, "i64 overflow")
|   |   if b < 0 and a < math.I64_MIN - b: return err(1, "i64 overflow")
|   |   return ok(a + b)
|
|   // a - b, or an error with code 1 if the difference does not fit in i64. For other integer types use trySub
|   [result<i64>]checkedSub(i64: a, i64: b) @pure
|   |   if b < 0 and a > math.I64_MAX + b: return err(1, "i64 overflow")
|   |   if b > 0 and a < math.I64_MIN + b: return err(1, "i64 overflow")
|   |   return ok(a - b)
|
|   // a * b, or an error with code 1 if the product does not fit in i64. For other integer types use tryMul
|   [result<i64>]checkedMul(i64: a, i64: b) @pure
|   |   if a == 0 or b == 0: return ok(0)
|   |   if a == -1
|   |   |   if b == math.I64_MIN: return err(1, "i64 overflow")
|   |   |   return ok(-b)
|   |   if b == -1
|   |   |   if a == math.I64_MIN: return err(1, "i64 overflow")
|   |   |   return ok(-a)
|   |   i64 product = a * b
|   |   if product / a != b: return err(1, "i64 overflow")
|   |   return ok(product)
|
|   // base to a whole power. Error code 1 is overflow of i64, 2 is a negative exponent. For other integer types use tryPow
|   [result<i64>]checkedPow(i64: base, i64: exponent) @pure
|   |   if exponent < 0: return err(2, "negative exponent")
|   |   i64 acc = 1
|   |   i64 b = base
|   |   i64 e = exponent
|   |   while e > 0
|   |   |   if e % 2 == 1
|   |   |   |   acc = checkedMul(acc, b)?
|   |   |   e = e / 2
|   |   |   if e > 0
|   |   |   |   b = checkedMul(b, b)?
|   |   return ok(acc)
|
|   // The nearest whole number, halves go to the even one as in IEEE 754: 2.5 gives 2.0, 3.5 gives 4.0. The error does not pile up in long
|   // sums
|   [f64]roundEven(f64: x) @pure
|   |   f64 low = floor(x)
|   |   f64 rest = x - low
|   |   if rest < 0.5: return low
|   |   if rest > 0.5: return low + 1.0
|   |   if rest != 0.5: return x // nan и бесконечность
|   |   if fmod(low, 2.0) == 0.0: return low
|   |   return low + 1.0
|
|   // Rounds to digits after the point, from 0 to 300, otherwise panics. Like fmt.fixed it rounds the exact binary value:
|   // 2.675 is in fact a little less, so roundTo(2.675, 2) is 2.67
|   [f64]roundTo(f64: x, i32: digits) @pure
|   |   if digits < 0 or digits > 300: panic("roundTo: digits must be from 0 to 300")
|   |   if !isFinite(x): return x
|   |   return ms_parse_f64(ms_fmt_fixed(x, digits))
|
|   // Integer division rounded down and not towards zero: floorDiv(-7, 2) is -4, while -7 / 2 is -3
|   [T]floorDiv<T>(T: a, T: b) @pure
|   |   T q = a / b
|   |   if a % b != 0 and (a < 0) != (b < 0): q = (q - 1)->T
|   |   return q
|
|   // The remainder with the sign of the divisor: floorMod(-7, 3) is 2, while -7 % 3 is -1. Handy for an index that goes around a circle
|   [T]floorMod<T>(T: a, T: b) @pure
|   |   T r = a % b
|   |   if r != 0 and (r < 0) != (b < 0): r = (r + b)->T
|   |   return r
|
|   // ---------- Проверяемая арифметика для любого целого типа ----------
|   // Оба числа одного типа, результат того же типа. Код ошибки 1: не влезло, 2: деление на ноль
|   // или отрицательная степень. checkedAdd и другие выше считают только в i64
|
|   // a + b for any integer type, or an error with code 1 if it does not fit in the type
|   [result<T>]tryAdd<T>(T: a, T: b) @pure
|   |   T r = (a + b)->T
|   |   if (b >= 0) != (r >= a): return err(1, "integer overflow")
|   |   return ok(r)
|
|   // a - b for any integer type, or an error with code 1 if it does not fit in the type
|   [result<T>]trySub<T>(T: a, T: b) @pure
|   |   T r = (a - b)->T
|   |   if (b >= 0) != (r <= a): return err(1, "integer overflow")
|   |   return ok(r)
|
|   // a * b for any integer type, or an error with code 1 if it does not fit in the type
|   [result<T>]tryMul<T>(T: a, T: b) @pure
|   |   T zero = 0
|   |   if a == 0 or b == 0: return ok(zero)
|   |   if b < 0 and b + 1 == 0: return trySub(zero, a) // r / -1 ниже само может не влезть
|   |   T r = (a * b)->T
|   |   T back = r / b
|   |   if back != a: return err(1, "integer overflow")
|   |   return ok(r)
|
|   // a / b for any integer type. Error code 1 is overflow (the smallest number divided by -1), 2 is division by zero
|   [result<T>]tryDiv<T>(T: a, T: b) @pure
|   |   T zero = 0
|   |   if b == 0: return err(2, "division by zero")
|   |   if b < 0 and b + 1 == 0: return trySub(zero, a)
|   |   T q = a / b
|   |   return ok(q)
|
|   // -a for any integer type, or an error with code 1 if it does not fit in the type
|   [result<T>]tryNeg<T>(T: a) @pure
|   |   T zero = 0
|   |   return trySub(zero, a)
|
|   // base to a whole power for any integer type. Error code 1 is overflow, 2 is a negative exponent
|   [result<T>]tryPow<T>(T: base, i32: exponent) @pure
|   |   if exponent < 0: return err(2, "negative exponent")
|   |   T acc = 1
|   |   T b = base
|   |   i32 e = exponent
|   |   while e > 0
|   |   |   if e % 2 == 1: acc = tryMul(acc, b)?
|   |   |   e = e / 2
|   |   |   if e > 0: b = tryMul(b, b)?
|   |   return ok(acc)
