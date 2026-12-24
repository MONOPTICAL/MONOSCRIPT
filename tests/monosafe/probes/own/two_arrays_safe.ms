// верно
[struct]Box
|   array<i32> kept = []
|   [void]keep(array<i32>: a)
|   |   self.kept = a
|   [void]drop()
|   |   if len(self.kept) > 0: pop(self.kept)
|   [array<i32>]raw()
|   |   return self.kept

[void]drop(array<i32>: x)
|   if len(x) > 0: pop(x)
[i32]main()
|   array<i32> a = [0]
|   array<i32> b = [1]
|   drop(b)
|   return a[0]
