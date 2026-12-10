// Функция namespace, вызванная выше своего определения, отдаёт result<Box>: тип должен совпасть с result<ns.Box>
// expect-output: 7
[namespace]ns
|   [struct]Box
|   |   i32 x = 0
|
|   [result<Box>]first()
|   |   return second(7)
|
|   [result<Box>]second(i32: x)
|   |   Box b = Box()
|   |   b.x = x
|   |   return ok(b)

[i32]main()
|   ns.Box b = ns.first()? else ns.Box()
|   echo(cstr(b.x))
|   return 0
