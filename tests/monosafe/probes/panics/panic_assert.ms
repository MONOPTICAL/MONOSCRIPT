// ошибка
use mono.tests
[i32]f(i32: n)
|   i32 k = n + 1
|   assert(k > 0, "must be positive")
|   return k
[i32]main()
|   return f(-5)
