// ошибка
[i32]main()
|   array<i32> a = [1, 2]
|   if a[0] == 0: return 0
|   unsafe
|   |   store(data(a), 0)
|   return 10 / a[0]
