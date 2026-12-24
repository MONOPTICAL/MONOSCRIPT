// верно
[struct]Stack
|   i32 count = 0
|   [i32]top()
|   |   if self.count == 0: panic("empty")
|   |   return self.count
[i32]f(Stack: s)
|   if s.count == 0: return 0
|   return s.top()
[i32]main()
|   return f(Stack())
