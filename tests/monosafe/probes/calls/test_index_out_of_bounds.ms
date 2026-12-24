// ошибка
use mono.tests
[i32]pick(array<i32>: a, i32: i)
|   return a[i]
[void]looks_past_the_end() @test
|   assert(pick([1], 1) == 1, "never")
[i32]main()
|   return pick([1], 1)
