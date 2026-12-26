// ошибка
[struct]P
|   i32 n = 1
|   [void]init(i32: x)
|   |   self.n = x
[i32]main()
|   P p = P(5)
|   p.init(0)
|   return 10 / p.n
