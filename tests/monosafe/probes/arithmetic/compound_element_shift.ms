// ошибка
[i32]f(array<i32>: a, i32: n)
|   if len(a) == 0: return 0
|   a[0] = a[0] shl n
|   return a[0]
[i32]main()
|   return f([1], 32)
