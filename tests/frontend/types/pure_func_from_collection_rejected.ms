// expect-error: Pure function cannot call a func taken from a collection or a field
[i32]p(map<string, func<i32, i32>>: t) @pure
|   return t["r"](4)

[i32]main()
|   map<string, func<i32, i32>> t = {}
|   return p(t)
