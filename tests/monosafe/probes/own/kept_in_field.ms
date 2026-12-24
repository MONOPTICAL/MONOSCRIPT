// ошибка
[struct]Box
|   array<i32> kept = []
|   [void]keep(array<i32>: a)
|   |   self.kept = a
|   [void]drop()
|   |   if len(self.kept) > 0: pop(self.kept)
|   [array<i32>]raw()
|   |   return self.kept
[i32]main()
|   array<i32> a = [1]
|   Box b = Box()
|   b.kept = a
|   b.drop()
|   return a[0]
