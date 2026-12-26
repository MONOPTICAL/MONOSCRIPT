// ошибка
[struct]Box
|   map<string, i32> m = {"a": 1}
[i32]f(Box: p, Box: q)
|   if !has(p.m, "a"): return 0
|   q.m = {}
|   return p.m["a"]
[i32]main()
|   Box b = Box()
|   return f(b, b)
