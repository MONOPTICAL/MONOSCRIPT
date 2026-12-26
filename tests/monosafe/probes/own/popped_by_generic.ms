// ошибка
[void]drop<T>(array<T>: x)
|   if len(x) > 0: pop(x)
[i32]main()
|   array<i32> a = [1]
|   drop(a)
|   return a[0]
