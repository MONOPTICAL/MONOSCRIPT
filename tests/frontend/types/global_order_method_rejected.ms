// expect-error: Global variable 'a' is used before it is created
[struct]S
|   i32 n = 1
|   [i32]get()
|   |   return f()
i32 z = S().get()
array<i32> a = [1, 2]
[i32]f()
|   return a[1]
[i32]main()
|   return z
