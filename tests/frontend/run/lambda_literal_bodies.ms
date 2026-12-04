// expect-output: 7
// expect-output: 2 1
// expect-output: 3
// expect-output: 30
// expect-output: 42
// expect-output: if ok
// Лямбда возвращает структуру и литералы массива и map, блок-лямбда пишется прямо внутри вызова
use
|> mono.core.arrays

[struct]P
|   i32 x = 7

[i32]apply(func<i32, i32>: f, i32: x)
|   return f(x)

[i32]main()
|   func<P> mk = [P]() -> P()
|   echo(cstr(mk().x))
|   func<array<i32>> pair = [array<i32>]() -> [1, 2]
|   func<map<string, i32>> one = [map<string, i32>]() -> {"a": 1}
|   echo(cstr(len(pair())) + " " + cstr(len(one())))
|   array<i32> a = [1, 2, 3]
|   echo(cstr(len(arrays.mapped(a, [i32](i32: v):
|   |   return v
|   ))))
|   array<i32> b = arrays.mapped(a, [i32](i32: v):
|   |   i32 r = v * 10
|   |   return r
|   )
|   echo(cstr(b[2]))
|   i32 r = apply([i32](i32: v):
|   |   i32 t = v * 2
|   |   return t
|   , 21)
|   echo(cstr(r))
|   if apply([i32](i32: v):
|   |   return v
|   , 1) == 1
|   |   echo("if ok")
|   return 0
