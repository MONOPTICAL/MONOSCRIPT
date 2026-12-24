// верно
[i32]f(array<i32>: a, i32: i)
|   if i < 0 or i >= len(a): return 0
|   if a[i] == 0 or a[i] == -1: return 0
|   return 10 / a[i]
[i32]main()
|   return f([0, 5], 0)
