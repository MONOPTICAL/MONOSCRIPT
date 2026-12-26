// ошибка
use mono.core.option
[i32]main()
|   Option<i32> a = Option()
|   Option<i32> b = copy(a)
|   a.set(1)
|   return b.unwrap()
