// ошибка
i32 g = 1
[i32]zero()
|   g = 0
|   return 1

[i32]main()
|   if g == 0: return 0
|   attempt
|   |   g = 0
|   |   panic("x")
|   panic info
|   |   echo("caught")
|   return 10 / g
