// ошибка
[u8]f(f64: x)
|   if x > -2.0 and x < 256.0: return x->u8
|   return 0->u8
[i32]main()
|   return f(-1.0)->i32
