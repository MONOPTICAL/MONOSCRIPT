// expect-runtime-error: abs: i32 overflow
use
|> mono.core.math

[i32]main()
|   i32 smallest = -2147483647 - 1
|   return math.abs(smallest)
