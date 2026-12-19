// expect-error: expects 2 arguments, got 3
[i32]sum(i32: a, i32: b)
|   return a + b

[i32]main()
|   return 1 |> sum(2, 3)
