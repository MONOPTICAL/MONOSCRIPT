// верно
use mono.core.option

[i32]f(Option<i32>: o)
|   if o.hasValue(): return o.unwrap()
|   return o.unwrapOr(0)
[i32]main()
|   Option<i32> o = Option()
|   return f(o)
