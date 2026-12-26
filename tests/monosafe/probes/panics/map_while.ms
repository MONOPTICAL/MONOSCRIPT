// ошибка
[i32]main()
|   map<string, i32> m = {"a": 1}
|   i32 i = 0
|   while has(m, "a") or i < 3
|   |   i += m["a"]
|   |   del(m, "a")
|   return 0
