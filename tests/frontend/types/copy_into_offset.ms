// expect-error: expected i32
[i32]main()
|   array<i32> a = []
|   copyInto(a, 0, a, "x", 0)
|   return 0
