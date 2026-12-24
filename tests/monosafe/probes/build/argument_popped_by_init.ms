// ошибка
[struct]P
|   i32 n = 1
|   [void]init(array<i32>: a)
|   |   if len(a) > 0: pop(a)
[i32]main()
|   array<i32> a = [1]
|   P p = P(a)
|   return a[0]
