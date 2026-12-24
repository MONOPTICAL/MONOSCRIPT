// ошибка
[struct]S
|   i32 n = 1
[void]f(S: s)
|   unsafe
|   |   store(addr(s.n), 0)
[i32]main()
|   S s = S()
|   f(s)
|   return 10 / s.n
