// ошибка
array<i32> g = [1, 2]
[struct]S
|   i32 n = 1
|   array<i32> xs = [1]
[i32]main()
|   S s = S()
|   s.xs = g
|   pop(s.xs)
|   return g[1]
