// верно
[i32]twice(i32: n)
|   return n * 2
[i32]main()
|   map<string, func<i32, i32>> t = {}
|   t["i"] = twice
|   t["l"] = [i32](i32: n) -> n + 1
|   return t["i"](1) + t["l"](1)
