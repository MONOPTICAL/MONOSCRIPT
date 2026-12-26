// ошибка
use mono.core.option

[i32]main()
|   Option<i32> o = Option()
|   o.set(1)
|   o.reset()
|   return o.unwrap()
