// expect-error: Only a func value can be called with (), got i32
[i32]main()
|   array<i32> a = [1]
|   return a[0](3)
