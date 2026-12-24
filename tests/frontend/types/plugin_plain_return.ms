// expect-error: a plugin call can always fail, return result<i32>
[extern]tools("tools.wasm")
|   [i32]count(string: text)

[i32]main()
|   return 0
