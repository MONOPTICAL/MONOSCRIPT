// ошибка
[struct]Box
|   map<string, i32> m = {}
|   [void]drop()
|   |   del(self.m, "a")
[i32]main()
|   map<string, i32> m = {"a": 1}
|   Box b = Box()
|   b.m = m
|   b.drop()
|   return m["a"]
