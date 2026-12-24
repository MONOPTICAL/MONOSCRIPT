// верно
[struct]P
|   array<i32> xs = []
|   [void]init(i32: x)
|   |   push(self.xs, x)
[i32]main()
|   array<i32> a = [0]
|   P p = P(1)
|   return a[0]
