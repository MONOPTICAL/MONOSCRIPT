// expect-error: Duplicate ok branch in match
[result<i32>]get()
|   return ok(1)
[i32]main()
|   match get()
|   |   ok(x): echo("" + x)
|   |   ok(y): echo("" + y)
|   return 0
