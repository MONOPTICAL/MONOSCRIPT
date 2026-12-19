// expect-error: constant variable
[i32]main()
|   const array<i32> a = []
|   reserve(a, 8)
|   return 0
