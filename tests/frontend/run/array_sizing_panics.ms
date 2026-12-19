// expect-output: make requires 0 <= length <= capacity
// expect-output: make requires 0 <= length <= capacity
// expect-output: array capacity out of range
// expect-output: resize requires a non-negative length
// expect-output: index 1 out of bounds (len 1)
// expect-output: init failed
// expect-output: 0
[struct]Broken
|   [void]init()
|   |   panic("init failed")

[i32]main()
|   array<i32> a = make<i32>(1, 3)
|   attempt
|   |   a = make<i32>(-1)
|   panic info
|   |   echo(info.message)
|   attempt
|   |   a = make<i32>(2, 1)
|   panic info
|   |   echo(info.message)
|   attempt
|   |   reserve(a, -1)
|   panic info
|   |   echo(info.message)
|   attempt
|   |   resize(a, -1)
|   panic info
|   |   echo(info.message)
|   attempt
|   |   echo(cstr(a[1]))
|   panic info
|   |   echo(info.message)
|   array<Broken> items = []
|   attempt
|   |   resize(items, 2)
|   panic info
|   |   echo(info.message)
|   echo(cstr(len(items)))
|   return 0
