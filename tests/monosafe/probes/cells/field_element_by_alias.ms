// ошибка
[struct]S
|   i32 n = 1
|   array<i32> xs = [1]

[i32]f(S: s, array<i32>: q)
|   if len(s.xs) == 0 or s.xs[0] == 0: return 0
|   q[0] = 0
|   return 10 / s.xs[0]
[i32]main()
|   S s = S()
|   return f(s, s.xs)
