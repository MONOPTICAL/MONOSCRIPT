// верно
[i32]f(map<string, i32>: m, string: k)
|   if !has(m, k): m[k] = 0
|   m[k] += 1
|   return m[k] - 1
[i32]main()
|   return f({}, "a")
