// ошибка
[i32]main()
|   map<string, i32> m = {"a": 1}
|   if has(m, "a"): return m["b"]
|   return 0
