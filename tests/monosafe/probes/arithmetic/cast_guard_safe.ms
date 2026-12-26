// верно
[i32]f(f64: x)
|   if x >= 0.0 and x < 100.0: return x->i32
|   return 0
[i32]main()
|   return f(0.5)
