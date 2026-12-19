// expect-error: Pipe input must have a value
[i32]main()
|   return echo("hi") |> _ + 1
