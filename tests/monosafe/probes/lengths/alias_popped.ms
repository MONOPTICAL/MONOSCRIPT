// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   array<i32> same = out
|   for x in a
|   |   push(out, x)
|   |   if x == 3: pop(same)
|   return out[2]
