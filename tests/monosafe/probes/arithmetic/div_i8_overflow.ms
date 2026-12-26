// ошибка
[i8]f(i8: a, i8: b)
|   if b == 0: return a
|   return a / b
[i32]main()
|   return f((-128)->i8, (-1)->i8)->i32
