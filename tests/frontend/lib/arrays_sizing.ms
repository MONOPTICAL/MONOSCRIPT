// expect-output: ok
use
|> mono.tests
|> mono.core.arrays

[array<T>]zeros<T>(T: example, i32: n) @pure
|   return make<T>(n)

[i32]main()
|   array<i32> a = make<i32>(3, 8)
|   assert_eq(len(a), 3)
|   assert_eq(capacity(a), 8)
|   assert_eq(a[2], 0)
|   arrays.fill(a, 42)
|   array<i32> alias = a
|   resize(alias, 1)
|   resize(a, 8)
|   assert_eq(a[0], 42)
|   assert_eq(alias[1], 0)
|   assert_eq(a[7], 0)
|   reserve(a, 2)
|   assert_eq(capacity(a), 8)
|   reserve(a, 100)
|   assert(capacity(alias) >= 100)
|   assert_eq(len(a), 8)
|   i32 cap = capacity(a)
|   for i in range(8, 100)
|   |   push(a, i)
|   assert_eq(capacity(a), cap)
|   assert_eq(a[99], 99)
|   resize(a, 1000)
|   assert_eq(a[99], 99)
|   assert_eq(a[999], 0)
|   array<u8> buf = make<u8>(0)
|   assert_eq(capacity(buf), 0)
|   push(buf, 255)
|   resize(buf, 24)
|   assert(buf[0] == 255 and buf[23] == 0)
|   array<f64> floats = zeros(1.5, 2)
|   assert(floats[1] == 0.0)
|   flags ^= make<i1>(1)
|   assert(!flags[0])
|   echo("ok")
|   return 0
