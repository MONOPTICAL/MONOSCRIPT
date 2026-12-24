// верно
[struct]In
|   array<i32> xs = []
[struct]Out
|   In inner = In()
[i32]main()
|   Out o = Out()
|   push(o.inner.xs, 0)
|   if len(o.inner.xs) == 0: return 1
|   return o.inner.xs[0]
