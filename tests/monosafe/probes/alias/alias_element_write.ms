// ошибка
[i32]main()
|   array<i32> a = [1]
|   array<array<i32>> g = [[]]
|   g[0] = a
|   array<i32> row = g[0]
|   if len(row) != 1: return 0
|   pop(a)
|   return row[0]
