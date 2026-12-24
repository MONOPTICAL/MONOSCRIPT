// верно
[i32]f(map<string, i32>: m, string: k)
|   requires has(m, k)
|   return m[k]
[i32]main()
|   map<string, i32> m = {"a": 0}
|   return f(m, "a")
