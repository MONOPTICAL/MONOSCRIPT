// ошибка
i32 g = 1
[i32]zero()
|   g = 0
|   return 1

[i32]main()
|   func<i32> f = [i32]() -> zero()
|   if g == 0: return 0
|   i32 t = f()
|   return 10 / g
