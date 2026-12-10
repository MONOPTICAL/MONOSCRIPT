// expect-output: caught: lcm: i64 overflow
use
|> mono.core.math

[i32]main()
|   attempt
|   |   echo(cstr(math.lcm(9223372036854775807, 2)))
|   panic info
|   |   echo("caught: " + info.message)
|   return 0
