// ошибка
[i32]f(map<string, i32>: m, string: k)
|   if !has(m, k): return 0
|   del(m, k)
|   return m[k]
[i32]main()
|   return f({"a": 1}, "a")
