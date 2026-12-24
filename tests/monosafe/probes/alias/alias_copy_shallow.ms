// ошибка
[i32]main()
|   array<i32> a = [1]
|   array<array<i32>> g = [a]
|   array<array<i32>> h = copy(g)
|   array<i32> row = h[0]
|   if len(row) != 1: return 0
|   pop(a)
|   return row[0]
