// ошибка
[void]swap(array<array<i32>>: a)
|   a[0] = []
[i32]main()
|   array<array<i32>> a = [[1]]
|   if len(a[0]) != 1: return 0
|   swap(a)
|   return a[0][0]
