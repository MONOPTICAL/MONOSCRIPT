// ошибка
use mono.tests
[i32]f(i32: n)
|   if n < 0: panic("negative")
|   return n
[i32]main()
|   assert_panics([void]():
|   |   i32 k = f(1)
|   )
|   return 0
