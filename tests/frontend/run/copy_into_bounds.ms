// expect-output: ok
use
|> mono.tests

[void]reject(i32: to, i32: from, i32: n)
|   array<i32> a = make<i32>(2, 20)
|   array<i32> b = [3, 4]
|   attempt
|   |   copyInto(a, to, b, from, n)
|   panic info
|   |   assert_eq(info.message, "copyInto: range out of bounds")
|   |   assert(a[0] == 0 and a[1] == 0)
|   |   return
|   fail("expected a panic")

[i32]main()
|   reject(-1, 0, 0)
|   reject(0, -1, 0)
|   reject(0, 0, -1)
|   reject(1, 0, 2)
|   reject(0, 1, 2)
|   reject(3, 0, 0)
|   reject(0, 3, 0)
|   reject(2147483647, 1, 1)
|   reject(1, 1, 2147483647)
|   array<i32> a = [1]
|   attempt
|   |   copyInto(a, 1, a)
|   panic info
|   |   echo("ok")
|   return 0
