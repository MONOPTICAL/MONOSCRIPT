// ошибка
[i32]f(array<i32>: a)
|   i32 i = 0
|   for x in a
|   |   i += 1
|   |   if a[i] == x: return 1
|   return 0
[i32]main()
|   return f([1])
