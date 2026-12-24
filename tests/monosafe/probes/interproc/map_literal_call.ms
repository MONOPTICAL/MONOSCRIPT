// ошибка
[i32]f(i32: x)
|   requires x > 0
|   return x
[i32]main()
|   map<string, i32> m = {"a": f(0)}
|   return 0
