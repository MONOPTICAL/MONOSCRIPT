// ошибка
[i32]small(f64: x)
|   i8 y = x->i8
|   return y->i32
[i32]f(i32: n)
|   if n < 0 or n > 100: return 0
|   return small(n->f64 * 1.5)
[i32]main()
|   return f(100)
