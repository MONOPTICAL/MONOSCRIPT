// expect-error: Global variable 'a' is used before it is created
i32 z = f()
const i32 a = 5
[i32]f()
|   return a
[i32]main()
|   return z
