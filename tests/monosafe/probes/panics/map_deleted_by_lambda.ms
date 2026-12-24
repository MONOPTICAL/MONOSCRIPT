// ошибка
[i32]main()
|   map<string, i32> m = {"a": 1}
|   func<void> f = [void]() -> del(m, "a")
|   f()
|   return m["a"]
