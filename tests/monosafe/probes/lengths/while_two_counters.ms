// ошибка
[i32]main()
|   array<i32> a = [1, 2, 3]
|   array<i32> out = []
|   i32 i = 0
|   while i < 3
|   |   if i != 1: push(out, i)
|   |   i += 1
|   return out[i - 1]
