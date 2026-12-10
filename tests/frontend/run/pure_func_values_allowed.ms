// expect-output: 16
// В @pure можно звать func-параметр, локальную func с лямбдой, параметром или @pure функцией
[i32]dbl(i32: x) @pure
|   return x * 2

[i32]p(func<i32, i32>: g, i32: x) @pure
|   func<i32, i32> a = g
|   func<i32, i32> b = dbl
|   func<i32, i32> c = [i32](i32: v) -> v + 1
|   a = c
|   return g(x) + a(x) + b(x)

[i32]main()
|   echo(cstr(p(dbl, 3)))
|   return 0
