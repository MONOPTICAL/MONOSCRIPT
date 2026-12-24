// expect-error: C function 'abs' is already declared with another signature
[extern]a("c")
|   [i32]abs(i32: v)
[extern]b("c")
|   [i64]abs(i64: v)
[void]main()
|   unsafe
|   |   echo(cstr(a.abs(1)))
