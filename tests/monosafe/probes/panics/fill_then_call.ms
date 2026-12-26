// ошибка
[struct]E
|   late i32 v
|   [void]clear()
|   |   unset self.v
|   [void]set()
|   |   self.v = 1
|   |   self.clear()
[i32]main()
|   E e = E()
|   e.set()
|   return e.v
