// expect-output: 4 5 3 q 1
// expect-output: 3 6
// expect-output: d
// Всё публичное из namespace доступно, приватное зовёт сам модуль. Локальная переменная важнее namespace
use ns_scope_lib, ns_scope_mid

[struct]Dir
|   string name = "d"

[i32]main()
|   i32 mode = tools.Mode.On->i32
|   echo(cstr(8 |> tools.half()) + " " + tools.LIMIT + " " + tools.over("abc") + " " + tools.same("q") + " " + mode)
|   tools.Item item = makeItem()
|   echo(cstr(item.x) + " " + item.twice())
|   tools ^= Dir()
|   echo(tools.name)
|   return 0
