// expect-error: Constant pipe input can only call @pure methods
use mono.core.strings

[i32]main()
|   const StringBuilder sb = StringBuilder()
|   sb |!> .append("no")
|   return 0
