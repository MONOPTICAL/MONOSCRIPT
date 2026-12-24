// ошибка
[struct]Box
|   array<i32> items = []
[i32]main()
|   Box b = Box()
|   push(b.items, 1)
|   array<array<i32>> g = [b.items]
|   array<i32> x = g[0]
|   if len(x) != 1 or len(b.items) != 1: return 0
|   pop(b.items)
|   return x[0]
