// expect-error: 9: Enum Color has no member named Pink
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   Color c = Color.Red
|   match c
|   |   Color.Pink: echo("r")
|   |   else: echo("e")
|   return 0
