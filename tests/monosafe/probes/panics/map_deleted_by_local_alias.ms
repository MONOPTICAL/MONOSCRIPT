// ошибка
[i32]main()
|   map<string, i32> m = {"a": 1}
|   map<string, i32> q = m
|   del(q, "a")
|   return m["a"]
