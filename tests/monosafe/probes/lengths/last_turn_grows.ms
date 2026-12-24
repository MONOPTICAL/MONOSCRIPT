// ошибка
[i32]main()
|   array<i32> a = [1, 2]
|   i32 n = 0
|   for x in a
|   |   n += 1
|   |   if n == 2: push(a, x)
|   return 0
