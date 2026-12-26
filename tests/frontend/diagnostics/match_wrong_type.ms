// expect-error: match works on an enum or result<T>, got i32
[i32]main()
|   i32 n = 1
|   match n
|   |   ok(x): echo("a")
|   |   err(_): echo("e")
|   return 0
