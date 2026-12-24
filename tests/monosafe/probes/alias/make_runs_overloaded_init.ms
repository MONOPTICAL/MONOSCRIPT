// ошибка
array<i32> g = [1]
[struct]T
|   i32 n = 0
|   [void]init(i32: x)
|   |   self.n = x
|   [void]init()
|   |   if len(g) > 0: pop(g)
[i32]main()
|   if len(g) != 1: return 0
|   array<T> t = make<T>(1)
|   return g[0]
