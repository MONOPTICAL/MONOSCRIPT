// ошибка
[struct]Box
|   array<i32> kept = []
|   [void]keep(array<i32>: a)
|   |   self.kept = a
|   [void]drop()
|   |   if len(self.kept) > 0: pop(self.kept)
|   [array<i32>]raw()
|   |   return self.kept
[void]give(Box: b, array<i32>: x)
|   array<i32> y = x
|   b.kept = y
[i32]main()
|   array<i32> a = [1]
|   Box b = Box()
|   give(b, a)
|   b.drop()
|   return a[0]
