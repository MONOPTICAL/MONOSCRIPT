// верно
[struct]P
|   i32 v = 0
|   [void]init(i32: x)
|   |   requires x > 0
|   |   self.v = x
[i32]main()
|   P p = P(1)
|   return p.v - 1
