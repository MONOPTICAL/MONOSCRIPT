// expect-error: 8: This branch never runs: Y has the same value as X
[enum]A
|   X = 1
|   Y = 1
[i32]main()
|   match A.X
|   |   A.X: return 1
|   |   A.Y: return 2
