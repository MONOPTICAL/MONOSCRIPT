// ошибка
use mono.core.option

[i32]main()
|   Option<i32> o = Option()
|   if o.hasValue(): return 0
|   return o.unwrap()
