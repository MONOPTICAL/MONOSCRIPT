// ошибка
[struct]S
|   array<i32> items = []
|   [void]drop()
|   |   if len(self.items) > 0: pop(self.items)
[i32]main()
|   S s = S()
|   push(s.items, 1)
|   s.drop()
|   return s.items[0]
