// expect-error: send:
[i32]main()
|   chan<i32> c = chan(4)
|   send(c, "x")
|   return 0
