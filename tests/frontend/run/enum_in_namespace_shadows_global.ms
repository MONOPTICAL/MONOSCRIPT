// Внутри namespace короткое Kind это свой enum ns.Kind, а не глобальный Kind с тем же именем
// expect-output: 7 1
[enum]Kind
|   A
|   B

[namespace]ns
|   [enum]Kind
|   |   X = 7
|
|   [i32]first() @pure
|   |   Kind k = Kind.X
|   |   return k->i32

[i32]main()
|   Kind g = Kind.B
|   echo(cstr(ns.first()) + " " + cstr(g))
|   return 0
