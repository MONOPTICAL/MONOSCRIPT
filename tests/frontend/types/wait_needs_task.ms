// expect-error: wait expects a task, got i32
[i32]main()
|   i32 x = 1
|   r ^= wait(x)
|   return 0
