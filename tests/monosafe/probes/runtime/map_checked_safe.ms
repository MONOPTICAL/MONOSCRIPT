// верно
[i32]main()
|   map<string, i32> m = {"a": 0}
|   if has(m, "a"): return m["a"]
|   return 0
