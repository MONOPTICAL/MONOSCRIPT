// expect-error: type array<string> cannot be passed to a plugin
[extern]tools("tools.wasm")
|   [result<i32>]count(array<string>: items)

[i32]main()
|   return 0
