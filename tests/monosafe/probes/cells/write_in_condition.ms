// ошибка
[i1]hit(array<i32>: b)
|   b[0] = 0
|   return true
[i32]f(array<i32>: a)
|   if len(a) < 2 or a[0] <= 0: return 0
|   if hit(a): echo("x")
|   return 10 / a[0]
[i32]main()
|   return f([1, 2])
