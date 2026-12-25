// expect-error: match needs at least one branch before else
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   Color c = Color.Red
|   match c
|   |   else: echo("r")
|   return 0
