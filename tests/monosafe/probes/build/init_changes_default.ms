// ошибка
[struct]P
|   i32 n = 1
|   [void]init()
|   |   self.n = 0
[i32]main()
|   P p = P()
|   return 10 / p.n
