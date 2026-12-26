// expect-error: A plugin takes no effect labels
[extern]tools("tools.wasm")
|   [result<i32>]count(string: text) @effects(fs.read)

[i32]main()
|   return 0
