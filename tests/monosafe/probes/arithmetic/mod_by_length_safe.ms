// верно
[i32]f(array<i32>: a, i32: hash)
|   if len(a) == 0 or hash < 0: return 0
|   return a[hash % len(a)]
[i32]main()
|   return f([0], 77)
