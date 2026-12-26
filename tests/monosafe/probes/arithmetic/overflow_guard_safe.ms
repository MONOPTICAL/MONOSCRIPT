// верно
[i32]f(i32: i, array<i32>: a)
|   if i < 0 or i >= len(a) - 1: return 0
|   return a[i + 1]
[i32]main()
|   return f(2147483647, [1])
