// ошибка
[i32]f(i32: i, array<i32>: a)
|   if i < 0: return 0
|   if i + 1 < len(a): return a[i + 1]
|   return 0
[i32]main()
|   return f(2147483647, [1])
