// expect-error: type array<i32> cannot be passed to a plugin
[extern]tools("tools.wasm")
|   [result<i32>]count(array<i32>: items)

[i32]main()
|   return 0
