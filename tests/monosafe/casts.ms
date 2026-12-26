// Приведение в середине выражения: без ->u8 индекс мог бы быть отрицательным, а ->i32 вмещает не всякое число
[i32]at(array<i32>: a, i16: w)
|   i32 i = (w->u8)->i32
|   if i < len(a): return a[i]
|   return 0

[i32]part(f64: x)
|   if x >= 0.0 and x <= 100.0: return (x->u8)->i32
|   return 0

[i32]main()
|   return at([1, 2], 3) + part(1.5)
