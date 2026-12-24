// expect-error: 'substr' is already a function of the MONOSCRIPT runtime, it cannot come from library 'foo'
[extern]foo("foo")
|   [i32]substr(i32: a)
[void]main()
|   unsafe
|   |   echo(cstr(foo.substr(1)))
