// ошибка
[struct]B
|   i32 n = 0
[B]same(B: b)
|   ensures result.n == 1
|   b.n = 1
|   return b
[i32]main()
|   B a = B()
|   B b = same(a)
|   a.n = 0
|   return 10 / b.n
