// ошибка
[i32]f(array<i32>: a)
|   i32 i = 0
|   if len(a) < 2 or a[i] == 0: return 0
|   i += 1
|   return 10 / a[i]
[i32]main()
|   return f([1, 0])
