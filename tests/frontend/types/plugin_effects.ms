// expect-error: A plugin has no effects
[extern]tools("tools.wasm")
|   [result<i32>]count(string: text) @effects(fs.read)

[i32]main()
|   return 0
