// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   for i in range(3, len(a))
|   |   push(out, i)
|   return out[0]
