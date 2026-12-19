// expect-error: constant variable
[i32]main()
|   const array<i32> a = [1]
|   copyInto(a, 0, a)
|   return 0
