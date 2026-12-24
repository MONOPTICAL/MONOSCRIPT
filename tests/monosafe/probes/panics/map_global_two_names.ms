// ошибка
map<string, i32> g = {"a": 1}
[i32]main()
|   map<string, i32> m = g
|   if !has(m, "a"): return 0
|   del(g, "a")
|   return m["a"]
