// ошибка
[struct]B
|   i32 n = 1
[i32]f(B: b)
|   ensures b.n == 1
|   attempt
|   |   return 1
|   finally
|   |   b.n = 0
|   return 2
[i32]main()
|   B b = B()
|   i32 r = f(b)
|   return 10 / b.n
