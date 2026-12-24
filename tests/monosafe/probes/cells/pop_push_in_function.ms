// ошибка
[void]swap(array<i32>: b)
|   if len(b) == 2
|   |   pop(b)
|   |   pop(b)
|   |   push(b, 0)
[i32]f(array<i32>: a)
|   if len(a) < 2 or a[0] <= 0: return 0
|   swap(a)
|   return 10 / a[0]
[i32]main()
|   return f([1, 2])
