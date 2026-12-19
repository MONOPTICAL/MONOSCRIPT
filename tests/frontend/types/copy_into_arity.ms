// expect-error: expects 3 or 5 arguments
[i32]main()
|   array<i32> a = []
|   copyInto(a, 0, a, 0)
|   return 0
