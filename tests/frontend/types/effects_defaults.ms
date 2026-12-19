// expect-error: undeclared effect 'io.stdout'
[i32]generate()
|   echo("created")
|   return 1

[struct]Record
|   i32 id = generate()

[i32]main() @effects()
|   Record item = Record()
|   return item.id
