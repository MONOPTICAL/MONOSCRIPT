// expect-error: 8: match does not handle Color.Green, Color.Blue: add the branches or else
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   Color c = Color.Red
|   match c
|   |   Color.Red: echo("r")
|   return 0
