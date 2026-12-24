// ошибка
[i32]f(map<i32, i32>: m, i32: k)
|   if !has(m, k): return 0
|   k += 1
|   return m[k]
[i32]main()
|   return f({1: 1}, 1)
