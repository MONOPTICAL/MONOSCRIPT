// ошибка
[T]first<T>(array<T>: a)
|   requires len(a) > 0
|   return a[0]
[i32]main()
|   array<i32> e = []
|   return first(e)
