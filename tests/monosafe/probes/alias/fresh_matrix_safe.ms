// верно
[i32]main()
|   array<array<i32>> g = []
|   array<i32> row = [1]
|   push(g, row)
|   push(row, 0)
|   return row[1]
