// expect-output: 9
[i32]twice(i32: x)
|   return x * 2

[i32]inc(i32: x)
|   return x + 1

[i32]main()
|   i32 n = 4
|   |   |> twice
|   |   |> inc
|   echo(cstr(n))
|   return 0
