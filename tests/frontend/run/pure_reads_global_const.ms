// expect-output: 26
// expect-output: limit is 16
// expect-output: 2.5
// expect-output: true
// expect-output: 1
// expect-output: 20
// expect-output: 30
// expect-output: requires failed in bump
// Global constants of scalar types and strings are visible in @pure functions,
// pure methods, generic functions, contracts and code run by a task.
const i32 LIMIT = 16
const string NAME = "limit"
const f64 HALF = 0.5
const char MARK = '#'
final STEP ^= 10

[enum]Color
|   Red
|   Green
const Color DEFAULT = Color.Green

[i32]clampAdd(i32: a, i32: b) @pure
|   requires a <= LIMIT
|   ensures result <= LIMIT + STEP
|   i32 s = a + b
|   if s > LIMIT + STEP: return LIMIT + STEP
|   return s

[string]describe() @pure
|   return NAME + " is " + LIMIT

[f64]scale(i32: x) @pure
|   return x * HALF

[i1]isMark(char: c) @pure
|   return c == MARK

[i32]colorCode() @pure
|   return DEFAULT->i32

[T]twice<T>(T: x) @pure
|   return x + x + STEP - STEP

[struct]Counter
|   i32 value = 0
|
|   [i32]room() @pure
|   |   return LIMIT + STEP + STEP - self.value

[i32]bump(i32: x)
|   requires x < LIMIT
|   return x + 1

[i32]main()
|   echo(cstr(clampAdd(16, 99)))
|   echo(describe())
|   echo(cstr(scale(5)))
|   echo(cstr(isMark('#')))
|   echo(cstr(colorCode()))
|   echo(cstr(twice(10)))
|   Counter c = Counter()
|   c.value = 6
|   t ^= spawn([i32]() -> c.room())
|   echo(cstr(wait(t)? else -1))
|   attempt
|   |   echo(cstr(bump(LIMIT)))
|   panic info
|   |   echo(info.message)
|   return 0
