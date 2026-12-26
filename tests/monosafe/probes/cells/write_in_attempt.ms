// ошибка
[i32]f(array<i32>: a)
|   if len(a) < 2 or a[0] <= 0: return 0
|   attempt
|   |   a[0] = 0
|   |   panic("x")
|   panic e
|   |   echo("p")
|   return 10 / a[0]
[i32]main()
|   return f([1, 2])
