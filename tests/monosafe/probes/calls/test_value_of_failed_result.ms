// ошибка
use mono.tests
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)
[void]reads_value() @test
|   assert(half(3).value == 1, "never")
[i32]main()
|   return half(3).value
