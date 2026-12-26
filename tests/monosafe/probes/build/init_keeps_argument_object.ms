// ошибка
[struct]In
|   i32 n = 1
[struct]Out
|   In inner = In()
|   [void]init(In: i)
|   |   self.inner = i
[i32]main()
|   In i = In()
|   Out o = Out(i)
|   i.n = 0
|   return 10 / o.inner.n
