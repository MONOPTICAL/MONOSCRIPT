// верно
[i32]f(i32: n)
|   if n < 0 or n > 1000: return 0
|   return (n->f64 * 1.5)->i32
[i32]main()
|   return f(0)
