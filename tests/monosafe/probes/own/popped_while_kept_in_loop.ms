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
|   i32 s = 0
|   for i in range(3)
|   |   s += a[0]
|   |   b.drop()
|   |   b.keep(a)
|   return a[0]
