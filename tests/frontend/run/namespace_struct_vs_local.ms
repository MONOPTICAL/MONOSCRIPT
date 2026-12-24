// expect-output: 5 1 9
// Локальная P важнее a.P, а a.P внутри a важнее функции P верхнего уровня
[i32]P()
|   return 9

[namespace]a
|   [struct]P
|   |   i32 x = 1
|   [i32]local()
|   |   [struct]P
|   |   |   i32 x = 5
|   |   return P().x
|   [i32]own()
|   |   return P().x

[i32]main()
|   echo(cstr(a.local()) + " " + a.own() + " " + P())
|   return 0
