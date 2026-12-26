// ошибка
[struct]V
|   array<i32> x = []
|   [i1]operator==(V: o)
|   |   if len(self.x) > 0: pop(self.x)
|   |   return true
[i32]main()
|   V a = V()
|   push(a.x, 1)
|   if a == a and a.x[0] == 1: return 1
|   return 0
