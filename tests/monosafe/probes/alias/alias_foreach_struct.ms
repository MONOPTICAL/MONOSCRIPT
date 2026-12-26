// ошибка
[struct]Box
|   array<i32> items = []
[i32]main()
|   Box b = Box()
|   push(b.items, 1)
|   array<Box> all = [b]
|   for c in all
|   |   if len(c.items) != 1 or len(b.items) != 1: return 0
|   |   pop(b.items)
|   |   return c.items[0]
|   return 0
