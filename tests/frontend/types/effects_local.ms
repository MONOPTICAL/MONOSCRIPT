// expect-error: undeclared effect 'io.stdout'
[i32]main() @effects()
|   func<void> local = [void]() -> echo("oops")
|   local()
|   return 0
