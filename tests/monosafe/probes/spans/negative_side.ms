// ошибка
[i32]f(i32: n)
|   if n > 1000: return 0
|   return (n->f64 * 2.0)->i32
[i32]main()
|   return f(-2147483647)
