// ошибка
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
[i32]both(St: a, St: b)
|   if len(a.items) != 1: return 0
|   i32 x = b.take()
|   return a.take() + x
[i32]main()
|   St s = St()
|   s.put(1)
|   return both(s, s)
