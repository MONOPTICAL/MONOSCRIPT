// ошибка
use mono.core.option

[i1]fill(Option<i32>: o)
|   o.set(1)
|   return true
[i32]f(i1: c)
|   Option<i32> o = Option()
|   if c and fill(o): echo("filled")
|   return o.unwrap()
[i32]main()
|   return f(false)
