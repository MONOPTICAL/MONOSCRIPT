// ошибка
array<i32> g = [1]
[struct]V
|   i32 x = 0
|   [V]operator+(V: o)
|   |   if len(g) > 0: pop(g)
|   |   return o
[i32]main()
|   if len(g) != 1: return 0
|   V a = V()
|   V c = a + a
|   return g[0]
