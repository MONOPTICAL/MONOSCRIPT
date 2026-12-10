// expect-runtime-error: clamp: lo > hi
use
|> mono.core.math

[i32]main()
|   return math.clamp(5, 10, 0)
