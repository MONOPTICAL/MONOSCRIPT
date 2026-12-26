// ошибка
i32 g = 1
[void]reset()
|   g = 0
[i32]main()
|   if g == 0: return 0
|   reset()
|   return 10 / g
