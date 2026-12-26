// expect-error: Unsupported operand type for '!': string, only i1
[result<string>]name()
|   return ok("a")

[result<void>]run()
|   if !name()?: echo("empty")
|   return ok()

[i32]main()
|   _ ^= run()
|   return 0
