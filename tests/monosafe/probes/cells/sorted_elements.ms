// ошибка
[i32]f(array<i32>: a)
|   if len(a) < 2 or a[0] <= 0: return 0
|   i32 t = a[0]
|   a[0] = a[1]
|   a[1] = t
|   return 10 / a[0]
[i32]main()
|   return f([1, 0])
