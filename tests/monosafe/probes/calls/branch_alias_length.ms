// ошибка
[i32]f(i32: n, array<i32>: a, array<i32>: b)
|   if len(a) != 2 or len(b) != 2: return 0
|   if n > 0: pop(b)
|   return a[1]
[i32]main()
|   array<i32> x = [1, 2]
|   return f(1, x, x)
