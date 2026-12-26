// верно
[i32]f(array<i32>: a, f64: x)
|   if len(a) < 10: return 0
|   if x >= 0.0 and x < 10.0: return a[x->i32]
|   return 0
[i32]main()
|   return f(make<i32>(10), 9.5)
