// ошибка
[struct]T
|   i32 n = 0
|   [void]init(array<i32>: a)
|   |   if len(a) > 0: pop(a)
[i32]main()
|   array<i32> a = [1]
|   i32 s = 0
|   for i in range(2)
|   |   s += a[0]
|   |   T t = T(a)
|   return s
