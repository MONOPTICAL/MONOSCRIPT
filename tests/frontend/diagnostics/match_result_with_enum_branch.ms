// expect-error: branches of a match on result<i32> are ok(name) and err(name)
[result<i32>]get()
|   return ok(1)
[i32]main()
|   match get()
|   |   Color.Red: echo("e")
|   |   else: echo("e")
|   return 0
