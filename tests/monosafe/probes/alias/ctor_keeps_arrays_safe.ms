// верно
[struct]P
|   i32 v = 0
|   [void]init(i32: x)
|   |   self.v = x
[i32]main()
|   array<i32> a = [0]
|   P p = P(1)
|   return a[0]
