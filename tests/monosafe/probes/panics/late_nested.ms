// ошибка
[struct]In
|   late i32 v
[struct]Out
|   late In inner
[i32]main()
|   Out o = Out()
|   if defined o.inner.v: return 1
|   return 0
