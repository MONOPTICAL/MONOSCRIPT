// ошибка
[struct]Box
|   array<i32> kept = []
|   [void]keep(array<i32>: a)
|   |   self.kept = a
|   [void]drop()
|   |   if len(self.kept) > 0: pop(self.kept)
|   [array<i32>]raw()
|   |   return self.kept

[void]f(Box: b)
|   b.drop()
[i32]main()
|   Box b = Box()
|   push(b.kept, 1)
|   f(b)
|   return b.kept[0]
