// ошибка
[struct]B
|   i32 n = 1
|   [void]grow()
|   |   ensures self.n >= 0
|   |   self.n = 0
[i32]main()
|   B b = B()
|   b.grow()
|   return 10 / b.n
