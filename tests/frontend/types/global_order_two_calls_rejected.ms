// expect-error: Global variable 'a' is used before it is created
[i32]f()
|   return g()
i32 z = f()
array<i32> a = [1, 2]
[i32]g()
|   return a[1]
[i32]main()
|   return z
