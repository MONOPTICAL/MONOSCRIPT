// ошибка
array<i32> g = []
[array<i32>]get()
|   return g
[i32]main()
|   g = [1]
|   array<i32> b = get()
|   if len(b) != 1 or len(g) != 1: return 0
|   pop(g)
|   return b[0]
