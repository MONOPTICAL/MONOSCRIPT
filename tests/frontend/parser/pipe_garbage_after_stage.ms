// expect-error: 7: Unexpected 'garbage' after the end of the statement
[i32]inc(i32: x)
|   return x + 1

[i32]main()
|   i32 a = 1
|   |> inc() garbage
|   return a
