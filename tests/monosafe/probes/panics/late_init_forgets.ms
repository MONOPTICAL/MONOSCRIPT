// ошибка
[struct]E
|   late string name
|   [void]init(i32: n)
|   |   if n > 0: self.name = "x"
[i32]main()
|   E e = E(0)
|   return len(e.name)
