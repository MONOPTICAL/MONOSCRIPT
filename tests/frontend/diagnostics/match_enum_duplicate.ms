// expect-error: 10: Duplicate Red branch in match
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   Color c = Color.Red
|   match c
|   |   Color.Red: echo("r")
|   |   Color.Red: echo("r")
|   |   else: echo("e")
|   return 0
