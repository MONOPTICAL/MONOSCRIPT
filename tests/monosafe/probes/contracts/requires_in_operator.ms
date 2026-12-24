// ошибка
[struct]V
|   i32 x = 0
|   [V]operator+(V: o)
|   |   requires o.x > 0
|   |   return o
[i32]main()
|   V a = V()
|   V b = V()
|   V c = a + b
|   return 0
