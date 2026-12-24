// ошибка
map<string, i32> g = {"a": 1}
[void]wipe()
|   del(g, "a")
[i32]main()
|   if !has(g, "a"): return 0
|   wipe()
|   return g["a"]
