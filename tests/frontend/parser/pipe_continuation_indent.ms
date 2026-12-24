// expect-error: 7: This |> continues the statement above and needs at least the same indentation
[i32]inc(i32: x)
|   return x + 1

[i32]main()
|   i32 a = 1
|> inc()
|   return a
