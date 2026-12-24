// ошибка
array<i32> g = [1]
[namespace]m
|   [struct]T
|   |   i32 n = 0
|   |   [void]init()
|   |   |   if len(g) > 0: pop(g)
|   [i32]f()
|   |   if len(g) != 1: return 0
|   |   array<T> t = make<T>(1)
|   |   return g[0]
[i32]main()
|   return m.f()
