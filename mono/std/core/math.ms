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
|
|   // Отбрасывает дробную часть к нулю: -2.7 -> -2.0
|   [f64]trunc(f64: x) @pure
|   |   return ms_math_trunc(x)
|
|   // Остаток с знаком x, как fmod в C: fmod(-7.5, 2.0) = -1.5
|   [f64]fmod(f64: x, f64: y) @pure
|   |   return ms_math_fmod(x, y)
|
|   [f64]cbrt(f64: x) @pure
|   |   return ms_math_cbrt(x)
|
|   [f64]hypot(f64: x, f64: y) @pure
|   |   return ms_math_hypot(x, y)
|
|   [f64]exp(f64: x) @pure
|   |   return ms_math_exp(x)
|
|   // Натуральный логарифм; log(0) = -math.INF, отрицательное число даёт nan
|   [f64]log(f64: x) @pure
|   |   return ms_math_log(x)
|
|   [f64]log2(f64: x) @pure
|   |   return ms_math_log2(x)
|
|   [f64]log10(f64: x) @pure
|   |   return ms_math_log10(x)
|
|   // Вне [-1, 1] даёт nan
|   [f64]asin(f64: x) @pure
|   |   return ms_math_asin(x)
|
|   [f64]acos(f64: x) @pure
|   |   return ms_math_acos(x)
|
|   [f64]atan(f64: x) @pure
|   |   return ms_math_atan(x)
|
|   // Угол точки (x, y) в радианах от -math.PI до math.PI, обрати внимание: сначала y
|   [f64]atan2(f64: y, f64: x) @pure
|   |   return ms_math_atan2(y, x)
|
|   [f64]sinh(f64: x) @pure
|   |   return ms_math_sinh(x)
|
|   [f64]cosh(f64: x) @pure
|   |   return ms_math_cosh(x)
|
|   [f64]tanh(f64: x) @pure
|   |   return ms_math_tanh(x)
|
|   [f64]toRadians(f64: degrees) @pure
|   |   return degrees * math.PI / 180.0
|
|   [f64]toDegrees(f64: radians) @pure
|   |   return radians * 180.0 / math.PI
|
|   // a при t = 0, b при t = 1
|   [f64]lerp(f64: a, f64: b, f64: t) @pure
|   |   return a + (b - a) * t
|
|   [T]min<T>(T: a, T: b) @pure
|   |   if b < a: return b
|   |   return a
|
|   [T]max<T>(T: a, T: b) @pure
|   |   if b > a: return b
|   |   return a
|
|   // -1, 0 или 1
|   [i32]sign(i64: x) @pure
|   |   if x < 0: return -1
|   |   if x > 0: return 1
|   |   return 0
|
|   // -1.0, 0.0 или 1.0; nan остаётся nan
|   [f64]sign(f64: x) @pure
|   |   if x < 0.0: return -1.0
|   |   if x > 0.0: return 1.0
|   |   return x
|
|   [i1]isInf(f64: x) @pure
|   |   return x == math.INF or x == -math.INF
|
|   // Не nan и не бесконечность
|   [i1]isFinite(f64: x) @pure
|   |   return x == x and !isInf(x)
|
|   // Целая степень base ** exponent; отрицательная степень или переполнение i64 дают панику
|   [i64]ipow(i64: base, i64: exponent) @pure
|   |   if exponent < 0
|   |   |   panic("ipow: negative exponent")
|   |   result<i64> r = checkedPow(base, exponent)
|   |   if !r.ok
|   |   |   panic("ipow: i64 overflow")
|   |   return r.value
|
|   // Сложение без переполнения: ошибка с кодом 1 вместо заворота
|   [result<i64>]checkedAdd(i64: a, i64: b) @pure
|   |   if b > 0 and a > math.I64_MAX - b: return err(1, "i64 overflow")
|   |   if b < 0 and a < math.I64_MIN - b: return err(1, "i64 overflow")
|   |   return ok(a + b)
|
|   [result<i64>]checkedSub(i64: a, i64: b) @pure
|   |   if b < 0 and a > math.I64_MAX + b: return err(1, "i64 overflow")
|   |   if b > 0 and a < math.I64_MIN + b: return err(1, "i64 overflow")
|   |   return ok(a - b)
|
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
|   // Степень с проверкой: отрицательная степень даёт ошибку с кодом 2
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
|   // Половина округляется к чётному, как в IEEE 754: 2.5 -> 2.0, 3.5 -> 4.0. В длинных суммах ошибка не копится
|   [f64]roundEven(f64: x) @pure
|   |   f64 low = floor(x)
|   |   f64 rest = x - low
|   |   if rest < 0.5: return low
|   |   if rest > 0.5: return low + 1.0
|   |   if rest != 0.5: return x // nan и бесконечность
|   |   if fmod(low, 2.0) == 0.0: return low
|   |   return low + 1.0
|
|   // До digits знаков после точки, от 0 до 300. Округляется точное двоичное значение, как в fmt.fixed:
|   // 2.675 на самом деле чуть меньше, поэтому roundTo(2.675, 2) = 2.67
|   [f64]roundTo(f64: x, i32: digits) @pure
|   |   if digits < 0 or digits > 300: panic("roundTo: digits must be from 0 to 300")
|   |   if !isFinite(x): return x
|   |   return ms_parse_f64(ms_fmt_fixed(x, digits))
|
|   // Деление целых с округлением вниз, а не к нулю: floorDiv(-7, 2) = -4, а -7 / 2 = -3
|   [T]floorDiv<T>(T: a, T: b) @pure
|   |   T q = a / b
|   |   if a % b != 0 and (a < 0) != (b < 0): q = (q - 1)->T
|   |   return q
|
|   // Остаток со знаком делителя: floorMod(-7, 3) = 2, а -7 % 3 = -1. Удобно для индекса по кругу
|   [T]floorMod<T>(T: a, T: b) @pure
|   |   T r = a % b
|   |   if r != 0 and (r < 0) != (b < 0): r = (r + b)->T
|   |   return r
|
|   // ---------- Проверяемая арифметика для любого целого типа ----------
|   // Оба числа одного типа, результат того же типа. Код ошибки 1: не влезло, 2: деление на ноль
|   // или отрицательная степень. checkedAdd и другие выше считают только в i64
|
|   [result<T>]tryAdd<T>(T: a, T: b) @pure
|   |   T r = (a + b)->T
|   |   if (b >= 0) != (r >= a): return err(1, "integer overflow")
|   |   return ok(r)
|
|   [result<T>]trySub<T>(T: a, T: b) @pure
|   |   T r = (a - b)->T
|   |   if (b >= 0) != (r <= a): return err(1, "integer overflow")
|   |   return ok(r)
|
|   [result<T>]tryMul<T>(T: a, T: b) @pure
|   |   T zero = 0
|   |   if a == 0 or b == 0: return ok(zero)
|   |   if b < 0 and b + 1 == 0: return trySub(zero, a) // r / -1 ниже само может не влезть
|   |   T r = (a * b)->T
|   |   T back = r / b
|   |   if back != a: return err(1, "integer overflow")
|   |   return ok(r)
|
|   [result<T>]tryDiv<T>(T: a, T: b) @pure
|   |   T zero = 0
|   |   if b == 0: return err(2, "division by zero")
|   |   if b < 0 and b + 1 == 0: return trySub(zero, a)
|   |   T q = a / b
|   |   return ok(q)
|
|   [result<T>]tryNeg<T>(T: a) @pure
|   |   T zero = 0
|   |   return trySub(zero, a)
|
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
