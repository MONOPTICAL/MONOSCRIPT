// expect-error: undeclared effect 'io.stdout'
[i32]main() @strict
|   echo("test")
|   return 0
