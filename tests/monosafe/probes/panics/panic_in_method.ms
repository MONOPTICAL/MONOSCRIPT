// ошибка
[struct]Stack
|   i32 count = 0
|   [i32]top()
|   |   if self.count == 0: panic("empty")
|   |   return self.count
[i32]main()
|   Stack s = Stack()
|   return s.top()
