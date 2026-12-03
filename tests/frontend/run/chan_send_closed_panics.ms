// expect-runtime-error: send on a closed channel
[i32]main()
|   chan<i32> c = chan(1)
|   close(c)
|   send(c, 1)
|   return 0
