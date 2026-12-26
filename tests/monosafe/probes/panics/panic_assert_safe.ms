// верно
use mono.tests
[i32]first(array<i32>: a)
|   assert(len(a) > 0, "empty")
|   return a[0]
[i32]main()
|   return first([0])
