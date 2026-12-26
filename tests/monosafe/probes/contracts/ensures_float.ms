// ошибка
[f64]half(f64: x)
|   ensures result > 1.0
|   return x / 2.0
[i32]main()
|   f64 r = half(1.0)
|   return 0
