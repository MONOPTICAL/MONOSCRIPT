// ошибка
[struct]S
|   i32 n = 1
|   array<i32> xs = [1]

[void]f(S: s)
|   s.n = 0
|   panic("x")
[i32]main()
|   S s = S()
|   attempt
|   |   f(s)
|   panic e
|   |   echo("p")
|   return 10 / s.n
