// ошибка
[struct]Box
|   array<i32> items = []
[i32]f(Box: x, Box: y)
|   if len(x.items) != 1 or len(y.items) != 1: return 0
|   pop(y.items)
|   return x.items[0]
[i32]main()
|   Box b = Box()
|   push(b.items, 1)
|   return f(b, b)
