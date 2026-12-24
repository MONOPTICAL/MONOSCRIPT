// ошибка
[struct]P
|   i32 n = 1
|   [void]reset()
|   |   self.n = 0
|   [void]init(i32: x)
|   |   self.reset()
[i32]main()
|   P p = P(5)
|   return 10 / p.n
