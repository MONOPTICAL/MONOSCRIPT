// верно
[struct]In
|   i32 n = 2
|   array<i32> xs = [4]
[struct]Out
|   In inner = In()
[i32]main()
|   Out o = Out()
|   return 8 / o.inner.n - o.inner.xs[0]
