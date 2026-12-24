// ошибка
[struct]S<T>
|   array<T> items = []
|   [void]drop()
|   |   if len(self.items) > 0: pop(self.items)
[i32]main()
|   S<i32> s = S()
|   push(s.items, 1)
|   if len(s.items) != 1: return 0
|   s.drop()
|   return s.items[0]
