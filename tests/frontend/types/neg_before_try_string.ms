// expect-error: Unsupported operand type for '-': string, only numbers
[result<string>]name()
|   return ok("a")

[result<void>]run()
|   i32 n = -name()?
|   return ok()

[i32]main()
|   _ ^= run()
|   return 0
