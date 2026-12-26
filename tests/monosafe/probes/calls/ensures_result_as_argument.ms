// ошибка
[struct]B
|   i32 n = 0
B g = B()
[B]make1()
|   ensures result.n == 1
|   g.n = 1
|   return g
[i32]zero()
|   g.n = 0
|   return 1
[i32]part(B: b, i32: k)
|   return k / b.n
[i32]main()
|   return part(make1(), zero())
