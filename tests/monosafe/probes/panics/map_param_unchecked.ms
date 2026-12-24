// ошибка
[i32]f(map<i32, i32>: m, i32: k)
|   return m[k]
[i32]main()
|   return f({1: 1}, 2)
