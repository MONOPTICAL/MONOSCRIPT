// ошибка
[i32]positive(i32: n)
|   requires n >= 0
|   return n
[struct]H
|   func<i32, i32> f = positive
[i32]main()
|   H h = H()
|   return h.f(-1)
