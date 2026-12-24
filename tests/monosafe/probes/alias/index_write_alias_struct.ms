// ошибка
[struct]Box
|   array<i32> items = []
[i32]main()
|   Box b = Box()
|   push(b.items, 1)
|   array<Box> all = [b]
|   Box c = all[0]
|   if len(c.items) != 1: return 0
|   resize(b.items, 0)
|   return c.items[0]
