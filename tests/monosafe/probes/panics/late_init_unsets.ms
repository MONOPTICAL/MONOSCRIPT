// ошибка
[struct]E
|   late string name
|   [void]init(i32: n)
|   |   self.name = "x"
|   |   if n > 0: unset self.name
[i32]main()
|   E e = E(1)
|   return len(e.name)
