// ошибка
[struct]V
|   array<i32> x = []
|   [V]operator+(V: o)
|   |   return o
[i32]main()
|   V a = V()
|   push(a.x, 1)
|   V c = a + a
|   if len(c.x) != 1 or len(a.x) != 1: return 0
|   pop(a.x)
|   return c.x[0]
