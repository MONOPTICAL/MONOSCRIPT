// expect-error: Global variable 'a' is used before it is created
[i32]call(func: g() -> i32)
|   return g()
i32 z = call([i32]() -> f())
array<i32> a = [1, 2]
[i32]f()
|   return a[1]
[i32]main()
|   return z
