// ошибка
[struct]Box
|   array<i32> kept = []
|   [void]keep(array<i32>: a)
|   |   self.kept = a
|   [void]drop()
|   |   if len(self.kept) > 0: pop(self.kept)
|   [array<i32>]raw()
|   |   return self.kept

[struct]Out
|   Box inner = Box()
|   [void]drop()
|   |   self.inner.drop()
[i32]main()
|   Out o = Out()
|   push(o.inner.kept, 1)
|   o.drop()
|   return o.inner.kept[0]
