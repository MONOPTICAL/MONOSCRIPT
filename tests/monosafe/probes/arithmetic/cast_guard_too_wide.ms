// ошибка
[i32]f(f64: x)
|   if x >= -2147483648.0 and x <= 2147483648.0: return x->i32
|   return 0
[i32]main()
|   return f(2147483648.0)
