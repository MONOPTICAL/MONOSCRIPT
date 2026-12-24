// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   for x in a
|   |   for y in range(x - 1)
|   |   |   push(out, y)
|   return out[3]
