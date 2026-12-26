// ошибка
[i32]drop(map<string, i32>: m)
|   del(m, "a")
|   return 1
[i32]use2(map<string, i32>: m, i32: x)
|   requires has(m, "a")
|   return m["a"]
[i32]main()
|   map<string, i32> m = {"a": 1}
|   return use2(m, drop(m))
