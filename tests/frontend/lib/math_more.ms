// expect-output: inf true true true false
// expect-output: 1.0 1.0 3.0 3.0
// expect-output: 0.7853981633974483 5.0 -2.0 -1.5
// expect-output: 3 2.5 -1 1.0 0
// expect-output: 180.0 2.5 6.283185307179586
// expect-output: 0.0 0.0 0.0
use
|> mono.core.math

[f64]area(f64: r) @pure
|   return math.PI * math.min(r, 10.0) ** 2.0 + math.log(1.0)

[i32]main()
|   echo(cstr(math.INF) + " " + cstr(math.isInf(-math.INF)) + " " + cstr(math.isNaN(math.NAN)) + " " + cstr(math.isFinite(1.0)) + " " + cstr(math.isFinite(math.NAN)))
|   echo(cstr(math.exp(0.0)) + " " + cstr(math.log(math.E)) + " " + cstr(math.log2(8.0)) + " " + cstr(math.log10(1000.0)))
|   echo(cstr(math.atan2(1.0, 1.0)) + " " + cstr(math.hypot(3.0, 4.0)) + " " + cstr(math.trunc(-2.7)) + " " + cstr(math.fmod(-7.5, 2.0)))
|   echo(cstr(math.min(3, 5)) + " " + cstr(math.max(2.5, 1.0)) + " " + cstr(math.sign(-9)) + " " + cstr(math.sign(0.5)) + " " + cstr(math.sign(0)))
|   echo(cstr(math.toDegrees(math.PI)) + " " + cstr(math.lerp(0.0, 10.0, 0.25)) + " " + cstr(math.TAU))
|   echo(cstr(math.asin(0.0)) + " " + cstr(math.tanh(0.0)) + " " + cstr(area(0.0)))
|   return 0
