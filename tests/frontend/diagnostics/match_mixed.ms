// expect-error: One match cannot mix ok/err with enum members
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   Color c = Color.Red
|   match c
|   |   Color.Red: echo("r")
|   |   err(_): echo("e")
|   return 0
