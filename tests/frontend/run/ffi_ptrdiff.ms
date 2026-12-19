// expect-output: ok
use
|> mono.tests

[i32]main()
|   const string text = "abc"
|   array<i32> a = [10, 20, 30]
|   unsafe
|   |   ptr<char> p = data(text)
|   |   assert_eq(load(ptrAdd(p, 1)), 'b')
|   |   assert_eq(load(data("")), '\0')
|   |   assert_eq((ptrAdd(p, 3) - data(text))->i32, 3)
|   |   ptr<i32> first = data(a)
|   |   ptr<i32> last = ptrAdd(first, 2)
|   |   isize distance = first - last
|   |   assert_eq(distance->i32, -2)
|   |   assert_eq((last - first)->i32, 2)
|   |   assert_eq((first - first)->i32, 0)
|   echo("ok")
|   return 0
