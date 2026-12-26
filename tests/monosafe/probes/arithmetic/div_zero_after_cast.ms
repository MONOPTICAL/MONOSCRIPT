// ошибка
[i32]f(i32: n)
|   if n == 0: return 0
|   i8 low = n->i8
|   return 10 / low
[i32]main()
|   return f(256)
