// ошибка
[struct]S
|   i32 n = 1
|   array<i32> xs = [1]

[i32]main()
|   array<S> all = [S()]
|   if all[0].n == 0: return 0
|   S z = S()
|   z.n = 0
|   all[0] = z
|   return 10 / all[0].n
