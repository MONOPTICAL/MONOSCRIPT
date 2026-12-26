// ошибка
use mono.core.option

[i32]f(Option<i32>: a, Option<i32>: b)
|   if !a.hasValue(): return 0
|   b.reset()
|   return a.unwrap()
[i32]main()
|   Option<i32> o = Option()
|   o.set(1)
|   return f(o, o)
