// ошибка
[struct]In
|   array<i32> xs = []
[struct]Out
|   In inner = In()
[i32]main()
|   In i = In()
|   push(i.xs, 1)
|   Out o = Out()
|   o.inner = i
|   In j = o.inner
|   if len(j.xs) != 1 or len(i.xs) != 1: return 0
|   pop(i.xs)
|   return j.xs[0]
