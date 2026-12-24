// верно
[struct]Log
|   string last = ""
|   [void]add(string: s)
|   |   self.last = s
[i32]f(map<string, i32>: m, Log: log)
|   if !has(m, "a"): return 0
|   log.add("x")
|   return m["a"]
[i32]main()
|   return f({"a": 0}, Log())
