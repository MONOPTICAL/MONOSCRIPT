// ошибка
[i32]f(string: s)
|   requires s == "ok"
|   return 0
[i32]main()
|   return f("no")
