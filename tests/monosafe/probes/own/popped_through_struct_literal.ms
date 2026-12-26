// ошибка
[struct]P
|   array<i32> xs = []
|   [void]init(array<i32>: x)
|   |   self.xs = x
|   [void]drop()
|   |   pop(self.xs)
[i32]main()
|   array<i32> a = [1]
|   P p = P(a)
|   p.drop()
|   return a[0]
