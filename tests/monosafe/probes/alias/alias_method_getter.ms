// ошибка
[struct]Box
|   array<i32> items = []
|   [array<i32>]all()
|   |   return self.items
[i32]main()
|   Box b = Box()
|   push(b.items, 1)
|   array<i32> x = b.all()
|   if len(x) != 1 or len(b.items) != 1: return 0
|   pop(b.items)
|   return x[0]
