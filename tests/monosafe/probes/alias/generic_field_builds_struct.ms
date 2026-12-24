// ошибка
array<i32> g = [1]
[struct]T
|   i32 n = 0
|   [void]init(i32: x)
|   |   self.n = x
|   [void]init()
|   |   if len(g) > 0: pop(g)
[struct]Holder<A>
|   A item
[i32]main()
|   if len(g) != 1: return 0
|   Holder<T> h = Holder()
|   return g[0]
