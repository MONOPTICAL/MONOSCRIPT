// ошибка
[struct]T
|   i32 n = 0
|   [void]init()
|   |   requires self.n > 0
|   |   self.n = 1
[i32]main()
|   array<T> t = make<T>(1)
|   return 0
