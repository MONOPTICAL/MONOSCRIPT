// expect-error: Variable not found: x
[result<i32>]get()
|   return ok(1)
[i32]main()
|   match get()
|   |   ok(x): echo("" + x)
|   |   err(_): echo("e")
|   echo("" + x)
|   return 0
