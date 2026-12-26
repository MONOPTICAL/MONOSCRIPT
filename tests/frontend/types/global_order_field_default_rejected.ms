// expect-error: Global variable 'a' is used before it is created
[struct]S
|   i32 n = f()
S s = S()
array<i32> a = [1, 2]
[i32]f()
|   return a[1]
[i32]main()
|   return s.n
