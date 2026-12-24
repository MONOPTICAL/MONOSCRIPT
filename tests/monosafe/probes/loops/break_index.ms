// ошибка
[i32]f(array<i32>: a)
|   i32 i = 0
|   while i < len(a)
|   |   if a[i] == 3: break
|   |   i += 1
|   return a[i]
[i32]main()
|   return f([1])
