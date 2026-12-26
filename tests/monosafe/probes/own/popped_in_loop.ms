// ошибка
[void]drop(array<i32>: x)
|   if len(x) > 0: pop(x)
[i32]main()
|   array<i32> a = [1]
|   for i in range(1)
|   |   drop(a)
|   return a[0]
