// expect-error: Tap cannot discard result
use mono.core.parse

[i32]main()
|   string x = "123" |!> parse.int32()
|   return 0
