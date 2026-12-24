// ошибка
[struct]T
|   i32 n = 0
|   [void]init(array<i32>: a)
|   |   if len(a) > 0: pop(a)
[i32]main()
|   array<i32> a = [1]
|   T t = T(a)
|   return a[0]
