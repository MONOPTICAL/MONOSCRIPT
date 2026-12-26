// ошибка
[void]take(array<i32>: a)
|   if len(a) > 0: pop(a)
[i32]main()
|   array<i32> a = [1]
|   take(a)
|   return a[0]
