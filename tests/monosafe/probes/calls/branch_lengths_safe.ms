// верно
[i32]f(i32: n, array<i32>: a)
|   if len(a) != 2: return 0
|   if n > 0: pop(a)
|   return a[0]
[i32]main()
|   return f(1, [1, 2])
