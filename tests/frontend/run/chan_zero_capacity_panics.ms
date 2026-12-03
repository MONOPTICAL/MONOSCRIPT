// expect-runtime-error: channel capacity must be at least 1
[i32]main()
|   chan<i32> c = chan(0)
|   return 0
