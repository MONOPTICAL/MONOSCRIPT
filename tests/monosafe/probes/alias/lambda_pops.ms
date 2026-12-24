// ошибка
[i32]main()
|   array<i32> a = [1]
|   func<void> f = [void]():
|   |   if len(a) > 0: pop(a)
|   f()
|   return a[0]
