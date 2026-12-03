// expect-runtime-error: close of a closed channel
[i32]main()
|   chan<i32> c = chan(1)
|   close(c)
|   close(c)
|   return 0
