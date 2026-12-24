// ошибка
[void]set(ptr<f64>: p)
|   unsafe
|   |   store(p, 100000000000.0)
[i32]main()
|   f64 x = 1.0
|   unsafe
|   |   set(addr(x))
|   return x->i32
