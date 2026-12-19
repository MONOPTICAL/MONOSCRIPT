// expect-error: undeclared effect 'io.stdout'
[i32]initialize()
|   echo("startup")
|   return 1

const i32 value = initialize()

[i32]main() @effects()
|   return value
