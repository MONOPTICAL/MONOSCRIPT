// expect-error: C function 'abs' is already declared from library 'c', it cannot also come from 'foo'
[extern]c("c")
|   [i32]abs(i32: a)
[extern]foo("foo")
|   [i32]abs(i32: a)
[void]main()
|   unsafe
|   |   echo(cstr(c.abs(1) + foo.abs(1)))
