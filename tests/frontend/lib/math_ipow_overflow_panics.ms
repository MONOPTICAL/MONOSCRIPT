// expect-output: caught: ipow: i64 overflow
// expect-output: caught: ipow: negative exponent
use
|> mono.core.math

[i32]main()
|   attempt
|   |   echo(cstr(math.ipow(10, 19)))
|   panic info
|   |   echo("caught: " + info.message)
|   attempt
|   |   echo(cstr(math.ipow(2, -1)))
|   panic info
|   |   echo("caught: " + info.message)
|   return 0
