// expect-error: undeclared effect 'io.stdout'
[void]first(i32: n)
|   if n > 0: second(n - 1)
|   echo("test")

[void]second(i32: n)
|   first(n)

[i32]main() @effects(fs.*)
|   second(2)
|   return 0
