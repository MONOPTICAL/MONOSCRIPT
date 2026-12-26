// ошибка
[struct]St
|   array<i32> items = []
|   i32 n = 0
|   [void]put(i32: x)
|   |   ensures len(self.items) == old(len(self.items)) + 1
|   |   if len(self.items) >= 2147483647: panic("full")
|   |   push(self.items, x)
|   [void]leave(M: m)
|   |   ensures len(self.items) == old(len(self.items)) + 1
|   |   push(self.items, 1)
|   |   m.stack = St()
|   [i32]take()
|   |   requires len(self.items) > 0
|   |   ensures len(self.items) == old(len(self.items)) - 1
|   |   return pop(self.items)
[struct]M
|   St stack = St()
[i32]main()
|   M m = M()
|   m.stack.leave(m)
|   return m.stack.take()
