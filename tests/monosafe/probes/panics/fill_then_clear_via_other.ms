// ошибка
[struct]E
|   late i32 v
|   [void]set(E: o)
|   |   self.v = 1
|   |   unset o.v
[i32]main()
|   E e = E()
|   e.set(e)
|   return e.v
