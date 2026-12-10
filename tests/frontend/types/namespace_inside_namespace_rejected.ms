// expect-error: Only an enum can be declared inside a namespace
[namespace]outer
|   [namespace]inner
|   |   [i32]f()
|   |   |   return 1

[i32]main()
|   return 0
