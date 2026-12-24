// ошибка
[struct]E
|   late i32 v
[i32]main()
|   E e = E()
|   attempt
|   |   panic("x")
|   |   e.v = 1
|   panic info
|   |   echo("c")
|   return e.v
