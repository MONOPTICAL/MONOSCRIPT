// expect-error: 2: A function cannot be named requires: this word starts a contract
[void]requires(i32: x)
|   echo(cstr(x))

[i32]main()
|   return 0
