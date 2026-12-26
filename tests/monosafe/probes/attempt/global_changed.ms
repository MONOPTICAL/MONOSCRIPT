// ошибка
i32 level = 1
[void]f()
|   level = 0
|   panic("x")
[i32]main()
|   level = 1
|   attempt
|   |   f()
|   panic e
|   |   echo("p")
|   return 10 / level
