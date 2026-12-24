// ошибка
[i32]f(i32: n)
|   if n < 0 or n > 2000000000: return 0
|   float x = n->float
|   return (x * 1.1)->i32
[i32]main()
|   return f(2000000000)
