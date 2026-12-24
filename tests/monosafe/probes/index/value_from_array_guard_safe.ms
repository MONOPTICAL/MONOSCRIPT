// верно
[i32]f(array<i32>: a, array<i32>: idx)
|   if len(idx) == 0: return 0
|   i32 i = idx[0]
|   if i < 0 or i >= len(a): return 0
|   return a[i]
[i32]main()
|   return f([1], [9])
