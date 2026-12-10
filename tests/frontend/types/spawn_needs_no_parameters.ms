// expect-error: spawn expects a function without parameters
[i32]twice(i32: x)
|   return x * 2

[i32]main()
|   t ^= spawn(twice)
|   return 0
