// верно
[struct]St
|   array<i32> items = []
|   i32 n = 0
|   [void]put(i32: x)
|   |   ensures len(self.items) == old(len(self.items)) + 1
|   |   if len(self.items) >= 2147483647: panic("full")
|   |   push(self.items, x)
|   [i32]take()
|   |   requires len(self.items) > 0
|   |   ensures len(self.items) == old(len(self.items)) - 1
|   |   return pop(self.items)
[struct]M
|   St stack = St()
|   i32 steps = 0
|   [i32]run()
|   |   self.steps += 1
|   |   if len(self.stack.items) < 1 or len(self.stack.items) > 100: return 0
|   |   i32 a = self.stack.take()
|   |   self.stack.put(a)
|   |   return self.stack.take()
[i32]main()
|   return M().run()
