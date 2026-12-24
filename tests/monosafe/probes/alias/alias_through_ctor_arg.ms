// ошибка
[struct]Box
|   array<i32> items = []
|   [void]init(array<i32>: a)
|   |   self.items = a
[i32]main()
|   array<i32> a = [1]
|   Box b = Box(a)
|   if len(b.items) != 1: return 0
|   pop(a)
|   return b.items[0]
