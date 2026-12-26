// ошибка
[i32]f(i32: n)
|   if n < 0: return 0
|   float x = n->float
|   return x->i32
[i32]main()
|   return f(2147483647)
