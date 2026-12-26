// ошибка
[i32]f(f64: x)
|   if x < 0.0 or x > 100.0: return 0
|   return x->i32
[i32]main()
|   f64 zero = 0.0
|   return f(zero / zero)
