// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   for x in a
|   |   push(out, x)
|   |   if x == 2: pop(out)
|   return out[2]
