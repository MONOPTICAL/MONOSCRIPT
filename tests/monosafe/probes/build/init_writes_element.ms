// ошибка
[struct]P
|   array<i32> xs = [1]
|   [void]init()
|   |   self.xs[0] = 0
[i32]main()
|   P p = P()
|   return 10 / p.xs[0]
