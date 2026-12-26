// ошибка
[struct]P
|   i32 n = 1
|   [void]init(i32: x)
|   |   if x > 3: self.n = 0
[i32]main()
|   P p = P(5)
|   return 10 / p.n
