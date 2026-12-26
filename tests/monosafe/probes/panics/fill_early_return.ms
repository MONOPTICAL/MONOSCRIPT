// ошибка
[struct]E
|   late i32 v
|   [void]set(i32: n)
|   |   if n < 0: return
|   |   self.v = n
[i32]main()
|   E e = E()
|   e.set(-1)
|   return e.v
