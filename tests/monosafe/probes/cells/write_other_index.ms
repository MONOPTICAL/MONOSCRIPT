// ошибка
[i32]f(array<i32>: a)
|   if len(a) < 2 or a[0] <= 0: return 0
|   i32 k = len(a) - 2
|   a[k] = 0
|   return 10 / a[0]
[i32]main()
|   return f([1, 2])
