// ошибка
[struct]In
|   late i32 v
[struct]Out
|   In i = In()
[i32]f(Out: a, Out: b)
|   if !defined a.i.v: return 0
|   b.i = In()
|   return a.i.v
[i32]main()
|   Out o = Out()
|   o.i.v = 5
|   return f(o, o)
