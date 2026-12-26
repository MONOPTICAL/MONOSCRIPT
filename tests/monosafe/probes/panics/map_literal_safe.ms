// верно
[i32]main()
|   map<string, i32> m = {"a": 0, "b": 1}
|   del(m, "b")
|   return m["a"]
