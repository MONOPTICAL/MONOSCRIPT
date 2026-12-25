// expect-error: else never runs
[result<i32>]get()
|   return ok(1)
[i32]main()
|   match get()
|   |   ok(x): echo("" + x)
|   |   err(_): echo("e")
|   |   else: echo("e")
|   return 0
