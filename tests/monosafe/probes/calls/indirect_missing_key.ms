// ошибка
[i32]twice(i32: n)
|   return n * 2
[i32]main()
|   map<string, func<i32, i32>> t = {}
|   t["i"] = twice
|   return t["j"](1)
