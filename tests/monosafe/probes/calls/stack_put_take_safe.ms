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
[i32]main()
|   St s = St()
|   s.put(1)
|   s.put(2)
|   i32 a = s.take()
|   return s.take() + a
