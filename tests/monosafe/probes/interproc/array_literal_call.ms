// ошибка
[i32]f(i32: x)
|   requires x > 0
|   return x
[i32]main()
|   array<i32> a = [f(0)]
|   map<string, i32> m = {"a": 1}
|   return 0
