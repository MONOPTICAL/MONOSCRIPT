// expect-output: 22 2.7
// math можно звать из @pure, а свои round и abs не конфликтуют с math.round и math.abs
use
|> mono.core.math

[f64]round(f64: x)
|   return x

[i64]abs(i64: x)
|   return x

[i64]score(i64: a, i64: b) @pure
|   return math.abs(a - b) + math.gcd(a, b) + math.clamp(a, 0, 10)

[i32]main()
|   echo(cstr(score(12, 18)) + " " + cstr(round(2.7)))
|   return 0
