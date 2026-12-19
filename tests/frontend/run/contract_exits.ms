// expect-output: ok
use mono.tests

[result<i32>]source()
|   return err(7, "oops")

[result<i32>]forward()
|   ensures result.ok
|   x ^= source()?
|   return ok(x)

[i32]panicFirst()
|   requires false
|   ensures old(1 / 0) == 1
|   return 0

[i32]bodyPanic()
|   ensures false
|   panic("body")
|   return 0

[i32]increment(i32: x)
|   ensures result == old(x) + 1
|   x += 1
|   return x

[i32]main()
|   i32 caught = 0
|   attempt
|   |   _ ^= forward()
|   panic info
|   |   assert_eq(info.message, "ensures failed in forward")
|   |   caught += 1
|   attempt
|   |   panicFirst()
|   panic info
|   |   assert_eq(info.message, "requires failed in panicFirst")
|   |   caught += 1
|   attempt
|   |   bodyPanic()
|   panic info
|   |   assert_eq(info.message, "body")
|   |   caught += 1
|   assert_eq(caught, 3)
|   assert_eq(increment(41), 42)
|   echo("ok")
|   return 0
