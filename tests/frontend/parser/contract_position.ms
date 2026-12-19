// expect-error: Contracts must be at the beginning
[i32]main()
|   i32 n = 1
|   ensures result == n
|   return n
