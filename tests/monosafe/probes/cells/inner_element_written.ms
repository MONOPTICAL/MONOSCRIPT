// ошибка
[i32]main()
|   array<array<i32>> a = [[1], [2]]
|   array<i32> x = a[0]
|   x[0] = 0
|   return 10 / a[0][0]
