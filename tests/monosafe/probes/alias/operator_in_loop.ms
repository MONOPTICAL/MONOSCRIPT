// ошибка
[struct]V
|   array<i32> x = []
|   [V]operator+(V: o)
|   |   if len(self.x) > 0: pop(self.x)
|   |   return o
[i32]main()
|   V a = V()
|   push(a.x, 1)
|   i32 s = 0
|   for i in range(2)
|   |   s += a.x[0]
|   |   V c = a + a
|   return s
