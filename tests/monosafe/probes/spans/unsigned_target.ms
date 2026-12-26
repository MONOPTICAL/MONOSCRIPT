// ошибка
[i32]small(f64: x)
|   u32 y = x->u32
|   return y->i32
[i32]f(i32: n)
|   if n < -10 or n > 100: return 0
|   return small(n->f64 * 1.5)
[i32]main()
|   return f(-10)
