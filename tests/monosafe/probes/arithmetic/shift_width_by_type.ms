// ошибка
[i64]f(i64: x, i32: n)
|   if n < 0 or n > 64: return x
|   return x shl n
[i32]main()
|   return f(1->i64, 64)->i32
