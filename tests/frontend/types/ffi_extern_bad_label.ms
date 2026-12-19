// expect-error: Only @pure is allowed on an extern declaration
[extern]c("c")
|   [usize]strlen(cstr: text) @strict

[i32]main()
|   return 0
