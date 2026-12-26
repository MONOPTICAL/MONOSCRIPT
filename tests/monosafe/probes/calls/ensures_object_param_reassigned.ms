// ошибка
[struct]B
|   i32 n = 0
[void]f(B: b)
|   ensures b.n == 7
|   b = B()
|   b.n = 7
[i32]main()
|   B b = B()
|   f(b)
|   return 10 / b.n
