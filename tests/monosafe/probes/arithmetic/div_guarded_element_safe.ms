// верно
[i32]f(array<i32>: a)
|   if len(a) == 0: return 0
|   if a[0] <= 0: return 0
|   return 10 / a[0]
[i32]main()
|   return f([0])
