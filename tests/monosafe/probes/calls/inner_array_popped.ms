// ошибка
[void]drop(array<array<i32>>: a)
|   if len(a) > 0 and len(a[0]) > 0: pop(a[0])
[i32]main()
|   array<i32> x = [1]
|   array<array<i32>> a = [x]
|   if len(x) != 1: return 0
|   drop(a)
|   return x[0]
