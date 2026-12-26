// верно
[i32]f(array<i32>: a, array<i32>: idx)
|   if len(idx) == 0: return 0
|   if idx[0] < 0 or idx[0] >= len(a): return 0
|   return a[idx[0]]
[i32]main()
|   return f([1], [9])
