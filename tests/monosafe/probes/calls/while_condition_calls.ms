// ошибка
[struct]B
|   i32 n = 3
|   [i1]more()
|   |   self.n -= 1
|   |   return self.n > -2
[i32]main()
|   B b = B()
|   i32 s = 0
|   if b.n != 3: return 0
|   while b.more()
|   |   s += 10 / b.n
|   return s
