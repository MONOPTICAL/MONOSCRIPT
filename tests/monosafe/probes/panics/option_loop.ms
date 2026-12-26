// ошибка
use mono.core.option
[i32]main()
|   Option<i32> a = Option()
|   a.set(1)
|   i32 s = 0
|   for i in range(3)
|   |   s += a.unwrap()
|   |   a.reset()
|   return s
