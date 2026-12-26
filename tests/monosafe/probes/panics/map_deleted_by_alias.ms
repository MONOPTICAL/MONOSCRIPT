// ошибка
[i32]f(map<string, i32>: m, map<string, i32>: q)
|   if !has(m, "a"): return 0
|   if has(q, "a"): del(q, "a")
|   return m["a"]
[i32]main()
|   map<string, i32> m = {"a": 1}
|   return f(m, m)
