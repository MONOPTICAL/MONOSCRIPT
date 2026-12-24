// ошибка
[i32]f(array<i32>: a)
|   requires a[0] > 0
|   return 0
[i32]main()
|   return f([])
