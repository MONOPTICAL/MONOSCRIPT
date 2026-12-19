[struct]Stack
|   array<i32> items = [42]
|   [i32]take()
|   |   requires len(self.items) > 0
|   |   ensures len(self.items) == old(len(self.items)) - 1
|   |   return pop(self.items)

[i32]main()
|   Stack s = Stack()
|   return s.take()
