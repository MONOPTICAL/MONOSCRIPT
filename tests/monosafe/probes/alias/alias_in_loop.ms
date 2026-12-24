// ошибка
[i32]main()
|   array<i32> a = [1]
|   array<array<i32>> g = []
|   for i in range(2)
|   |   if len(g) == 1
|   |   |   array<i32> row = g[0]
|   |   |   if len(row) != 1: return 0
|   |   |   pop(a)
|   |   |   return row[0]
|   |   if len(g) < 5: push(g, a)
|   return 0
