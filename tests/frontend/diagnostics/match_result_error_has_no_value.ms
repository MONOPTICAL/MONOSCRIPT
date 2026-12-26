// expect-error: result<void> has no value
[result<i32>]get()
|   return ok(1)
[i32]main()
|   match get()
|   |   ok(x): echo("" + x)
|   |   err(e): echo("" + e.value)
|   return 0
