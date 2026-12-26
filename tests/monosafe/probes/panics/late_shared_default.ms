// ошибка
[struct]In
|   late i32 v
[struct]Out
|   late In i
[i32]main()
|   In x = In()
|   Out o = Out()
|   o.i = x
|   x.v = 1
|   unset x.v
|   return o.i.v
