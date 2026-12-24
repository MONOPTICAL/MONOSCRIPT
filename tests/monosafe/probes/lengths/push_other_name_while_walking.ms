// ошибка
[void]f(array<i32>: a, array<i32>: b)
|   for x in a
|   |   push(b, x)
[i32]main()
|   array<i32> a = [1]
|   f(a, a)
|   return 0
