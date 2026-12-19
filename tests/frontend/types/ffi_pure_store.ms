// expect-error: store: not allowed in a @pure function
[i32]poke() @pure
|   i32 x = 0
|   unsafe
|   |   store(addr(x), 5)
|   return x

[i32]main()
|   return poke()
