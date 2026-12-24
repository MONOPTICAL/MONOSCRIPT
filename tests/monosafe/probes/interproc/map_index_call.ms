// ошибка
[i32]f(i32: x)
|   requires x > 0
|   return x
[i32]main()
|   map<i32, i32> m = {0: 0}
|   return m[f(0)]
