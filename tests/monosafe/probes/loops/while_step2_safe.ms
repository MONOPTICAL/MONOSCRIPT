// верно
[i32]f(array<i32>: a)
|   i32 i = 0
|   i32 s = 0
|   while i < len(a) - 1
|   |   s += a[i] + a[i + 1]
|   |   i += 2
|   return s
[i32]main()
|   return f([1, 2, 3]) - 3
