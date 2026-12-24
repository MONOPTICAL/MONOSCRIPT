// ошибка
[struct]W<T>
|   i32 n = 0
|   [void]init(array<T>: a)
|   |   if len(a) > 0: pop(a)
[i32]main()
|   array<i32> a = [1]
|   W<i32> w = W(a)
|   return a[0]
