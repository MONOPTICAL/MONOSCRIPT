// ошибка
[struct]Box
|   map<string, i32> m = {}
Box g = Box()
[void]keep(map<string, i32>: m)
|   g.m = m
[i32]main()
|   map<string, i32> m = {"a": 1}
|   keep(m)
|   del(g.m, "a")
|   return m["a"]
