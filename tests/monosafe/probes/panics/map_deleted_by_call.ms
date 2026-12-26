// ошибка
[void]drop(map<string, i32>: m)
|   del(m, "a")
[i32]main()
|   map<string, i32> m = {"a": 1}
|   drop(m)
|   return m["a"]
