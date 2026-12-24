// ошибка
[struct]Box
|   array<i32> items = []
[void]keep(Box: b, array<i32>: a)
|   b.items = a
[i32]main()
|   array<i32> a = [1]
|   Box b = Box()
|   keep(b, a)
|   if len(a) != 1 or len(b.items) != 1: return 0
|   pop(a)
|   return b.items[0]
