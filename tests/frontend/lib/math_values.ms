// expect-output: 5 5000000000 2.5 0.0
// expect-output: 1024.0 1.4142135623730951
// expect-output: 4.0 nan
// expect-output: -3.0 -2.0 3.0 -3.0
// expect-output: 10 0.0
// expect-output: 1.0 1.0 0.0
// expect-output: true false
// expect-output: 6 6 0 7
// expect-output: 12 12 0
// expect-output: 3.141592653589793 2.718281828459045
use
|> mono.core.math

[i32]main()
|   i32 small = -5
|   i32 positive = math.abs(small)
|   echo(cstr(positive) + " " + cstr(math.abs(-5000000000)) + " " + cstr(math.abs(-2.5)) + " " + cstr(math.abs(-0.0)))
|   echo(cstr(math.pow(2.0, 10.0)) + " " + cstr(math.pow(2.0, 0.5)))
|   echo(cstr(math.sqrt(16.0)) + " " + cstr(math.sqrt(-1.0)))
|   echo(cstr(math.floor(-2.5)) + " " + cstr(math.ceil(-2.5)) + " " + cstr(math.round(2.5)) + " " + cstr(math.round(-2.5)))
|   echo(cstr(math.clamp(15, 0, 10)) + " " + cstr(math.clamp(-1.5, 0.0, 1.0)))
|   echo(cstr(math.sin(math.PI / 2.0)) + " " + cstr(math.cos(0.0)) + " " + cstr(math.tan(0.0)))
|   echo(cstr(math.isNaN(math.sqrt(-1.0))) + " " + cstr(math.isNaN(1.0)))
|   echo(cstr(math.gcd(12, 18)) + " " + cstr(math.gcd(-12, 18)) + " " + cstr(math.gcd(0, 0)) + " " + cstr(math.gcd(0, -7)))
|   echo(cstr(math.lcm(4, 6)) + " " + cstr(math.lcm(-4, 6)) + " " + cstr(math.lcm(0, 5)))
|   echo(cstr(math.PI) + " " + cstr(math.E))
|   return 0
