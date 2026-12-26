// верно
[i32]f(map<string, i32>: m)
|   if has(m, "a") and m["a"] > 0: return 1
|   return 0
[i32]main()
|   return f({})
