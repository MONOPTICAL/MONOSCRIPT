// expect-error: Expected a match branch
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   Color c = Color.Red
|   match c
|   |   5: echo("r")
|   return 0
