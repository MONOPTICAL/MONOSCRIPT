// ошибка
use mono.tests
[i32]f(i32: n)
|   if n < 0: panic("negative")
|   return n
[i32]g(i32: x)
|   assert_panics([void]():
|   |   i32 k = f(x)
|   )
|   return 0
[i32]main()
|   return g(-1) + g(1)
