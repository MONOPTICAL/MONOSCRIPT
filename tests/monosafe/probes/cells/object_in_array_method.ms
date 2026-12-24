// ошибка
[struct]S
|   i32 n = 1
|   [void]drop()
|   |   self.n = 0
[i32]main()
|   array<S> all = [S()]
|   if all[0].n == 0: return 0
|   all[0].drop()
|   return 10 / all[0].n
