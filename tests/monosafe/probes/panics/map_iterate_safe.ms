// верно
[i32]f(map<string, i32>: m)
|   i32 s = 0
|   for k in m
|   |   s += m[k]
|   |   m[k] = 0
|   return s
[i32]main()
|   return f({"a": 0})
