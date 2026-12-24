// ошибка
[i32]f(map<string, i32>: m)
|   if has(m, "a") or has(m, "b"): return m["a"]
|   return 0
[i32]main()
|   return f({"b": 1})
