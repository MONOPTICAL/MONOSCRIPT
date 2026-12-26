// Функция паникует, если условие ложно, значит, после неё оно верно. Это верно и для assert, и для своих функций
use mono.tests

[void]notEmpty(array<i32>: a, string: name)
|   if len(a) == 0: panic(name + " is empty")

[i32]first(array<i32>: a)
|   assert(len(a) > 0, "empty")
|   return a[0]

[i32]single(array<i32>: a)
|   assert_eq(len(a), 1)
|   return a[0]

[i32]named(array<i32>: a)
|   notEmpty(a, "a")
|   return a[0]

[i32]at(array<i32>: a, i32: i)
|   assert(i >= 0 and i < len(a))
|   return a[i]

[i32]failed(array<i32>: a)
|   if len(a) == 0: fail("empty")
|   return a[0]

[i32]main()
|   return first([1]) + single([2]) + named([3]) + at([4, 5], 1) + failed([6]) - 17
