// expect-error: Expected indented match branches
[enum]Color
|   Red
|   Green
|   Blue
[i32]main()
|   match Color.Red
|   return 0
