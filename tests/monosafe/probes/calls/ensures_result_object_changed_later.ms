// ошибка
[struct]B
|   i32 n = 0
B g = B()
[B]make1()
|   ensures result.n == 1
|   g.n = 1
|   return g
[void]zero()
|   g.n = 0
[i32]main()
|   B b = make1()
|   zero()
|   return 10 / b.n
