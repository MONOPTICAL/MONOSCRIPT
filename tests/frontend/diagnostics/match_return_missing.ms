// expect-error: 
[enum]Color
|   Red
|   Green
|   Blue
[i32]f(Color: c)
|   match c
|   |   Color.Red: return 1
|   |   else: echo("x")
[i32]main()
|   return f(Color.Red)
