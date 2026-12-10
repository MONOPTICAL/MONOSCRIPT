// expect-output: 3 20 2
// expect-output: 2 false
// expect-output: #30 #1
// expect-output: 0
use
|> mono.core.maps

[i32]main()
|   map<string, i32> a = {"x": 1, "y": 2}
|   map<string, i32> b = {"y": 20, "z": 30}
|   m ^= maps.merge(a, b)
|   echo(cstr(len(m)) + " " + cstr(m["y"]) + " " + cstr(a["y"]))
|   f ^= maps.filter(m, [i1](string: k, i32: v) -> v > 5)
|   echo(cstr(len(f)) + " " + cstr(has(f, "x")))
|   map<string, string> t = maps.mapValues(m, [string](i32: v) -> "#" + v)
|   echo(t["z"] + " " + t["x"])
|   map<i32, i32> empty = {}
|   echo(cstr(len(maps.filter(empty, [i1](i32: k, i32: v) -> true))))
|   return 0
