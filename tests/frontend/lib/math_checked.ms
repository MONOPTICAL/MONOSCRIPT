// expect-output: false 1 i64 overflow
// expect-output: false false -5 true
// expect-output: false 4611686018427387904 2
// expect-output: 4611686018427387904 -27 1
use
|> mono.core.math

[i32]main()
|   r ^= math.checkedAdd(math.I64_MAX, 1)
|   echo(cstr(r.ok) + " " + cstr(r.code) + " " + r.error)
|   echo(cstr(math.checkedSub(math.I64_MIN, 1).ok) + " " + cstr(math.checkedMul(math.I64_MIN, -1).ok) + " " + cstr(math.checkedMul(-1, 5).value) + " " + cstr(math.checkedMul(3000000000, 3000000000).ok))
|   echo(cstr(math.checkedPow(2, 63).ok) + " " + cstr(math.checkedPow(2, 62).value) + " " + cstr(math.checkedPow(2, -1).code))
|   echo(cstr(math.ipow(2, 62)) + " " + cstr(math.ipow(-3, 3)) + " " + cstr(math.ipow(7, 0)))
|   return 0
