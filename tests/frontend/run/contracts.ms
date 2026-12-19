// expect-output: ok
use mono.tests

[i32]clamp(i32: x, i32: low, i32: high) @pure
|   requires low <= high
|   ensures result >= low and result <= high
|   if x < low: return low
|   if x > high: return high
|   result ^= x
|   return result

[void]append<T>(array<T>: a, T: x)
|   requires len(a) < 2147483647
|   ensures len(a) == old(len(a)) + 1
|   ensures a[len(a) - 1] == x
|   push(a, x)

[i32]cleanup()
|   ensures result == 12
|   attempt
|   |   return 11
|   finally
|   |   return 12

[i32]bad(i32: x)
|   requires x > 0
|   ensures result > x
|   return x

[i32]main()
|   assert_eq(clamp(1, 2, 3), 2)
|   assert_eq(clamp(3, 2, 3), 3)
|   assert_eq(clamp(5, 2, 3), 3)
|   array<i32> numbers = []
|   append(numbers, 7)
|   assert_eq(numbers[0], 7)
|   assert_eq(cleanup(), 12)
|   i32 caught = 0
|   attempt
|   |   bad(0)
|   panic info
|   |   assert_eq(info.message, "requires failed in bad")
|   |   caught += 1
|   attempt
|   |   bad(1)
|   panic info
|   |   assert_eq(info.message, "ensures failed in bad")
|   |   caught += 1
|   assert_eq(caught, 2)
|   echo("ok")
|   return 0
