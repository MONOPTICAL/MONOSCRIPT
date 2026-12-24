// верно
use mono.core.parse
[i32]main()
|   result<i32> r = parse.int32("0")
|   if !r.ok: return 1
|   return r.value
