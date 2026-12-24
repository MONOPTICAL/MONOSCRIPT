// ошибка
[struct]C
|   i32 n = 3
|   [i32]get()
|   |   return self.n
[i32]main()
|   C c = C()
|   i32 s = 0
|   for i in range(5)
|   |   s += 10 / c.get()
|   |   c.n -= 1
|   return s
