// expect-error: Unsupported operand types for comparison: Color and Other
[enum]Color
|   Red
|   Green
|   Blue
[enum]Other
|   Red
[i32]main()
|   match Color.Red
|   |   Other.Red: return 1
|   |   else: return 2
