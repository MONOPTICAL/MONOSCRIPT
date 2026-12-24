// ошибка
[i32]f(i32: n)
|   if n < 0 or n > 1000000000: return 0
|   return (n->f64 * 3.0)->i32
[i32]main()
|   return f(1000000000)
