// ошибка
[i32]main()
|   array<i32> x = [1]
|   array<array<i32>> a = [x, x]
|   if len(a[0]) != 1 or len(a[1]) != 1: return 0
|   pop(a[0])
|   return a[1][0]
