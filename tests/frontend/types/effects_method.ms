// expect-error: undeclared effect 'io.stdout'
[struct]Logger
|   i32 id = 1
|   [void]log()
|   |   echo(cstr(self.id))

[i32]main() @effects()
|   Logger instance = Logger()
|   instance.log()
|   return 0
