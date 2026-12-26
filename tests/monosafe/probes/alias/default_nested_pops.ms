// ошибка
array<i32> g = [1]
[i32]take()
|   if len(g) > 0: pop(g)
|   return 0
[struct]In
|   i32 n = take()
[struct]T
|   In inner = In()
[i32]main()
|   if len(g) != 1: return 0
|   T t = T()
|   return g[0]
