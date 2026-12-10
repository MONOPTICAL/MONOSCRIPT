[string]show(i32: x)
|   return "int " + x

[string]show(string: s)
|   return "str " + s

[string]twice(string: s)
|   return show(s) + show(2)
