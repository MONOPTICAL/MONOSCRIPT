// ошибка
[struct]B
|   i32 n = 1
|   [i32]next()
|   |   ensures result == old(self.n) or result == 0
|   |   self.n = 0
|   |   return self.n
[i32]main()
|   B b = B()
|   return 10 / b.next()
