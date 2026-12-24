// ошибка
[i32]main()
|   array<i32> a = [1]
|   attempt
|   |   pop(a)
|   |   panic("x")
|   panic e
|   |   echo("caught")
|   return a[0]
