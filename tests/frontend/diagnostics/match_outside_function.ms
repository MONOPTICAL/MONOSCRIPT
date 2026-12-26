// expect-error: match outside of function
[enum]Color
|   Red
match Color.Red
|   Color.Red: echo("r")
[i32]main()
|   return 0
