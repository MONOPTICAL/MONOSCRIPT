// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   for i in range(3)
|   |   push(out, i)
|   |   i += 1
|   return out[2]
