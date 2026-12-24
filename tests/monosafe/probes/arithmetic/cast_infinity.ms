// ошибка
[i32]f(f64: x)
|   if x < 0.0 or x > 1.0: return 0
|   return (1.0 / x)->i32
[i32]main()
|   return f(0.0)
