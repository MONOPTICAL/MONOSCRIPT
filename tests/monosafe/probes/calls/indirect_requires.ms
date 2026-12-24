// ошибка
[i32]inv(i32: n)
|   requires n != 0
|   return 10 / n
[i32]main()
|   map<string, func<i32, i32>> t = {}
|   t["i"] = inv
|   return t["i"](0)
