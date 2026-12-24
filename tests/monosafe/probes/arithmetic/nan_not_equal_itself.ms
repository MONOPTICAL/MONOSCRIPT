// ошибка
[i32]f(i32: n)
|   f64 z = 0.0
|   f64 x = z / z
|   if n > 0: x = z / z
|   if x == x: return 0
|   return 10 / (n - 1)
[i32]main()
|   return f(1)
