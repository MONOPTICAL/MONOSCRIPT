// expect-error: Name the error: err(name), or err(_)
[result<i32>]get()
|   return ok(1)
[i32]main()
|   match get()
|   |   ok(x): echo("" + x)
|   |   err(): echo("e")
|   return 0
