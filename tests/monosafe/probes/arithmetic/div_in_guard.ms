// ошибка
[i32]f(array<i32>: a, i32: n)
|   i32 i = 10 / n
|   if i < 0 or i >= len(a): return 0
|   return a[i]
[i32]main()
|   return f([1], 0)
