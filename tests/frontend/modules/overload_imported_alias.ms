// expect-output: int 7
// expect-output: str b
use
|> overload_lib -> show : sh

[i32]main()
|   echo(sh(7))
|   echo(sh("b"))
|   return 0
