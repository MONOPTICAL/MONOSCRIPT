// expect-output: 2
array<i32> a = [1, 2]
i32 z = f()
[i32]f()
|   return a[1]
[i32]main()
|   echo(cstr(z))
|   return 0
