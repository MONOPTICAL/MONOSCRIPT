// ошибка
[map<string, i32>]same(map<string, i32>: m)
|   return m
[i32]main()
|   map<string, i32> m = {"a": 1}
|   map<string, i32> q = same(m)
|   del(q, "a")
|   return m["a"]
