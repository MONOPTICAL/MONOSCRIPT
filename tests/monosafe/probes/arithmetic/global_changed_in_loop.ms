// ошибка
i32 g = 1
[i32]zero()
|   g = 0
|   return 1

[i32]main()
|   i32 s = 0
|   if g == 0: return 0
|   for i in range(3)
|   |   s += 10 / g
|   |   if i == 1: s += zero()
|   return s
