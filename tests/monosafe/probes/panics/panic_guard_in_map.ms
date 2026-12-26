// ошибка
use mono.core.arrays
[i32]f(i32: n)
|   if n < 0: panic("negative")
|   return n
[i32]main()
|   array<i32> r = arrays.mapped([1, -1], f)
|   return len(r) - 2
