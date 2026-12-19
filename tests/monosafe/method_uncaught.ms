[struct]Stack
|   array<i32> items = []
|   [i32]take()
|   |   requires len(self.items) > 0
|   |   return pop(self.items)

[i32]main()
|   Stack s = Stack()
|   return s.take()
