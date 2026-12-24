// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   for x in a
|   |   push(out, x)
|   |   if x == 3: out = []
|   return out[2]
