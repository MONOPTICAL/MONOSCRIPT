// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   i32 s = 0
|   for i in range(len(a))
|   |   s += a[i]
|   |   pop(a)
|   return s
