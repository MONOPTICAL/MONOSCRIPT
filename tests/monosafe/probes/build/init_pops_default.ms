// ошибка
[struct]P
|   array<i32> xs = [1]
|   [void]init()
|   |   pop(self.xs)
[i32]main()
|   P p = P()
|   return p.xs[0]
