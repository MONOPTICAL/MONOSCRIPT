// верно
[struct]Box
|   map<string, i32> m = {}
|   [i32]get(string: k)
|   |   if has(self.m, k): return self.m[k]
|   |   return 0
[i32]main()
|   Box b = Box()
|   return b.get("a")
