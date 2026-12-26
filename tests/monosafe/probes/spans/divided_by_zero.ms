// ошибка
[i32]f(i32: n)
|   if n < 0 or n > 100: return 0
|   return (1.0 / n->f64)->i32
[i32]main()
|   return f(0)
