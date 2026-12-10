// expect-output: 0
use
|> mono.core.os

[i32]main()
|   echo(cstr(len(os.args())))
|   return 0
