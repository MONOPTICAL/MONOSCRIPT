// ошибка
[i32]f(i32: n)
|   if n < 0 or n > 1000000: return 0
|   return (n->f64 / 0.0001)->i32
[i32]main()
|   return f(1000000)
