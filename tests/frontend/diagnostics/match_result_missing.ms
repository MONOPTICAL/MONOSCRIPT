// expect-error: match does not handle err: add the branch or else
[result<i32>]get()
|   return ok(1)
[i32]main()
|   match get()
|   |   ok(x): echo("" + x)
|   return 0
