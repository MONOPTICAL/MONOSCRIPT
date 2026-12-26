// ошибка
[struct]In
|   i32 n = 1
|   [void]init()
|   |   self.n = 0
[struct]Out
|   In inner = In()
[i32]main()
|   Out o = Out()
|   return 10 / o.inner.n
