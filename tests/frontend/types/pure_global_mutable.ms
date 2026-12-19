// expect-error: Variable not found: counter
// A mutable global stays hidden from @pure functions.
i32 counter = 1

[i32]read() @pure
|   return counter

[i32]main()
|   return read()
