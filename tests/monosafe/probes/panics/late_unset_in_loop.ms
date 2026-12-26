// ошибка
[struct]E
|   late string name

[i32]main()
|   E e = E()
|   e.name = "x"
|   i32 s = 0
|   for i in range(3)
|   |   s += len(e.name)
|   |   unset e.name
|   return s
