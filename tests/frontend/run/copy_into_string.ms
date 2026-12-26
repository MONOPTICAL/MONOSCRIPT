// expect-output: ok
// copyInto берёт байты прямо из строки
use
|> mono.tests

[void]reject(i32: to, i32: from, i32: n)
|   array<char> a = make<char>(3)
|   attempt
|   |   copyInto(a, to, "abcd", from, n)
|   panic info
|   |   assert_eq(info.message, "copyInto: range out of bounds")
|   |   assert(a[0] == '\0' and a[2] == '\0')
|   |   return
|   fail("expected a panic")

[string]middle(string: text) @pure @effects()
|   array<char> part = make<char>(2)
|   copyInto(part, 0, text, 1, 2)
|   return cstr(part)

[i32]main()
|   array<char> a = make<char>(5)
|   copyInto(a, 0, "hello")
|   assert_eq(cstr(a), "hello")
|   copyInto(a, 3, "abc", 1, 2)
|   assert_eq(cstr(a), "helbc")
|   copyInto(a, 5, "")
|   copyInto(a, 5, "abc", 3, 0)
|   assert_eq(cstr(a), "helbc")
|   assert_eq(middle("wxyz"), "xy")
|   copyInto(a, 0, "ю" + "!")
|   assert_eq(cstr(a), "ю!bc")
|   reject(0, 0, 4)
|   reject(0, 3, 2)
|   reject(-1, 0, 1)
|   reject(0, -1, 1)
|   reject(0, 0, -1)
|   reject(2147483647, 1, 1)
|   reject(1, 1, 2147483647)
|   echo("ok")
|   return 0
