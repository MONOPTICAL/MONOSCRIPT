// expect-error: else must be the last branch
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   Color c = Color.Red
|   match c
|   |   Color.Red: echo("r")
|   |   else: echo("e")
|   |   Color.Blue: echo("b")
|   return 0
