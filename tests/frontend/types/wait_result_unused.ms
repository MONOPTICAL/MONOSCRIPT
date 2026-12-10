// expect-error: The result is not used
[i32]main()
|   t ^= spawn([i32]() -> 1)
|   wait(t)
|   return 0
