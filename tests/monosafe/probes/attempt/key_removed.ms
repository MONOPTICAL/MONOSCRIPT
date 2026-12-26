// ошибка
[i32]main()
|   map<string, i32> m = {"a": 1}
|   attempt
|   |   del(m, "a")
|   |   panic("x")
|   panic e
|   |   echo("p")
|   return m["a"]
