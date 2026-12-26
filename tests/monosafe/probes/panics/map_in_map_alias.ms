// ошибка
[i32]main()
|   map<string, map<string, i32>> mm = {"a": {"b": 1}}
|   map<string, i32> q = mm["a"]
|   if !has(q, "b"): return 0
|   del(mm["a"], "b")
|   return q["b"]
