// expect-output: ok
// Округление к чётному и до знаков, деление с округлением вниз, проверяемая арифметика на краях каждого типа
use
|> mono.tests
|> mono.core.math

[string]show<T>(result<T>: r)
|   if !r.ok: return "e" + r.code
|   return "" + r.value

[void]edges<T>(T: low, T: high)
|   T one = 1
|   T zero = 0
|   T two = 2
|   assert_eq(show(math.tryAdd(high, one)), "e1")
|   assert_eq(show(math.tryAdd(high, zero)), "" + high)
|   assert_eq(show(math.trySub(low, one)), "e1")
|   assert_eq(show(math.trySub(high, high)), "0")
|   assert_eq(show(math.tryMul(high, two)), "e1")
|   assert_eq(show(math.tryMul(high, one)), "" + high)
|   assert_eq(show(math.tryDiv(high, zero)), "e2")
|   assert_eq(show(math.tryDiv(low, one)), "" + low)
|   assert_eq(show(math.tryPow(two, 5)), "32")
|   assert_eq(show(math.tryPow(two, 64)), "e1")
|   assert_eq(show(math.tryPow(two, -1)), "e2")
|   // У знаковых типов положительных чисел на одно меньше
|   if low < 0
|   |   T minus = (zero - one)->T
|   |   assert_eq(show(math.tryNeg(low)), "e1")
|   |   assert_eq(show(math.tryDiv(low, minus)), "e1")
|   |   assert_eq(show(math.tryMul(low, minus)), "e1")
|   |   assert_eq(show(math.tryMul(minus, low)), "e1")
|   |   assert_eq(show(math.tryPow((zero - two)->T, 3)), "-8")
|   else: assert_eq(show(math.tryNeg(one)), "e1")

[i32]main()
|   i8 a = -128
|   i8 b = 127
|   edges(a, b)
|   i16 c = -32768
|   i16 d = 32767
|   edges(c, d)
|   edges(-2147483647 - 1, 2147483647)
|   i64 e = -9223372036854775807
|   i64 f = 9223372036854775807
|   edges(e - 1, f)
|   u8 g = 0
|   u8 h = 255
|   edges(g, h)
|   u32 i = 0
|   u32 j = 4294967295
|   edges(i, j)
|   u64 k = 0
|   edges(k, bnot k)
|
|   array<f64> values = [0.5, 1.5, 2.5, -1.5, -2.5, 0.49999999999999994]
|   array<f64> even = [0.0, 2.0, 2.0, -2.0, -2.0, 0.0]
|   for n in range(len(values))
|   |   assert_eq(math.roundEven(values[n]), even[n])
|   assert_eq(math.roundTo(2.675, 2), 2.67)
|   assert_eq(math.roundTo(1234.5678, 0), 1235.0)
|   assert_eq(math.roundTo(math.INF, 2), math.INF)
|   assert_eq(math.floorDiv(-7, 2), -4)
|   assert_eq(math.floorDiv(7, 2), 3)
|   assert_eq(math.floorDiv(-8, 2), -4)
|   assert_eq(math.floorMod(-7, 3), 2)
|   assert_eq(math.floorMod(7, -3), -2)
|   assert_eq(math.floorMod(-6, 3), 0)
|   echo("ok")
|   return 0
