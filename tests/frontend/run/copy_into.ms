// expect-output: ok
use
|> mono.tests

[array<T>]duplicate<T>(array<T>: src) @pure
|   array<T> dst = make<T>(len(src))
|   copyInto(dst, 0, src)
|   return dst

[i32]main()
|   array<i32> a = [1, 2, 3, 4, 5]
|   array<i32> alias = a
|   copyInto(alias, 1, a, 0, 4)
|   assert(a[0] == 1 and a[1] == 1 and a[4] == 4)
|   copyInto(a, 0, alias, 1, 4)
|   assert(a[0] == 1 and a[1] == 2 and a[3] == 4 and a[4] == 4)
|   array<i32> b = make<i32>(6, 100)
|   copyInto(b, 2, a, 1, 3)
|   assert(b[1] == 0 and b[2] == 2 and b[4] == 4 and b[5] == 0)
|   assert(len(b) == 6 and capacity(b) == 100)
|   array<i32> empty = make<i32>(0)
|   copyInto(empty, 0, empty)
|   copyInto(a, 5, empty)
|   copyInto(a, 5, b, 6, 0)
|   array<u8> bytes = [0, 128, 255]
|   array<u8> other = duplicate(bytes)
|   bytes[1] = 1
|   assert(other[1] == 128 and other[2] == 255)
|   array<array<i32>> rows = [a, b]
|   copyInto(rows, 1, rows, 0, 1)
|   rows[0][0] = 99
|   gc_collect()
|   assert(rows[1][0] == 99)
|   array<string> words = ["one", "two"]
|   array<string> out = make<string>(3)
|   copyInto(out, 1, words)
|   assert_eq(out[2], "two")
|   echo("ok")
|   return 0
