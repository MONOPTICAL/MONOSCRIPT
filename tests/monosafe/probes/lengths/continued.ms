// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   for x in a
|   |   if x == 2: continue
|   |   push(out, x)
|   return out[len(a) - 1]
