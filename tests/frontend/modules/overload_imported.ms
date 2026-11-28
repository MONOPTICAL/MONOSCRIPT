// expect-output: int 5
// expect-output: str a
// expect-output: str bint 2
use
|> overload_lib

[i32]main()
|   echo(show(5))
|   echo(show("a"))
|   echo(twice("b"))
|   return 0
