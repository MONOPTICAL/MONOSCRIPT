// ошибка
[i32]drop(map<string, i32>: m)
|   del(m, "a")
|   return 1
[i32]main()
|   map<string, i32> m = {"a": 1}
|   return drop(m) + m["a"]
