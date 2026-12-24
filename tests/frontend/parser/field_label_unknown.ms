// expect-error: A field can only be marked @private, not @pure
[struct]P
|   i32 x = 1 @pure
[void]main()
|   P p = P()
|   echo(cstr(p.x))
