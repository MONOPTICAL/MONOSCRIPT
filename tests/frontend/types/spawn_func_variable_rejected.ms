// expect-error: spawn takes a lambda or a function name
[i32]main()
|   func<i32> f = [i32]() -> 1
|   t ^= spawn(f)
|   return 0
