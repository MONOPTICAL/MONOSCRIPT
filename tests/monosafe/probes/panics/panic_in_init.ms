// ошибка
[struct]P
|   i32 v = 0
|   [void]init(i32: n)
|   |   if n < 0: panic("negative")
|   |   self.v = n
[i32]main()
|   P p = P(-1)
|   return p.v
