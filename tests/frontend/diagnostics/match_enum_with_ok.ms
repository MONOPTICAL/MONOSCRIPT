// expect-error: ok and err branches need a result<T>, got Color
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   Color c = Color.Red
|   match c
|   |   ok(x): echo("r")
|   |   err(_): echo("e")
|   return 0
