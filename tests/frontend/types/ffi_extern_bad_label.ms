// expect-error: Only @pure and @effects are allowed on an extern declaration
[extern]c("c")
|   [usize]strlen(cstr: text) @strict

[i32]main()
|   return 0
