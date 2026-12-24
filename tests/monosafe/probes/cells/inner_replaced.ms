// ошибка
[i32]main()
|   array<array<i32>> a = [[1], [2]]
|   if len(a[0]) != 1: return 0
|   a[0] = []
|   return a[0][0]
