// expect-error: Global variable 'a' is used before it is created
i32 z = f()
i32 a = 5
[i32]f()
|   a = 7
|   return 1
[i32]main()
|   return a
