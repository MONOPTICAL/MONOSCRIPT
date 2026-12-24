// ошибка
[struct]C
|   i32 n = 1
|   [i32]get()
|   |   return self.n
|   [void]zero()
|   |   self.n = 0
[i32]main()
|   C c = C()
|   i32 a = c.get()
|   c.zero()
|   if a != 0: return 10 / c.get()
|   return 0
