// expect-error: Variable not found: XS
// A constant array is only protected at the top level, and returning it would share
// a mutable object, so @pure functions cannot read it.
const array<i32> XS = [1, 2]

[array<i32>]items() @pure
|   return XS

[i32]main()
|   return len(items())
