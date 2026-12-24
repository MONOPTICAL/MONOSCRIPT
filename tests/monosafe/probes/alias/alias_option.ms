// ошибка
use mono.core.option
[i32]main()
|   array<i32> a = [1]
|   Option<array<i32>> o = Option()
|   o.set(a)
|   array<i32> b = o.unwrap()
|   if len(a) != 1 or len(b) != 1: return 0
|   pop(a)
|   return b[0]
