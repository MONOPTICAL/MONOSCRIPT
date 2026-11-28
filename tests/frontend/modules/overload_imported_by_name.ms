// expect-error: 6: Function show is overloaded and cannot be passed by name
use
|> overload_lib

[i32]main()
|   f ^= show
|   return 0
