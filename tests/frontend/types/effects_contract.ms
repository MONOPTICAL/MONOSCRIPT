// expect-error: undeclared effect 'fs.write'
[i32]version() @effects(fs.write)
|   return 1

[i32]main() @effects()
|   return version()
