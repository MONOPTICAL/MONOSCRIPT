// ошибка
[i32]main()
|   map<string, i32> m = {"a": 1}
|   array<map<string, i32>> xs = [m]
|   del(xs[0], "a")
|   return m["a"]
