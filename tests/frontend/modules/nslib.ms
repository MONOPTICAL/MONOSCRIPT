[namespace]ns
|   [i32]inner(i32: x) @private
|   |   return x * 10
|   [i32]outer(i32: x)
|   |   echo("outer")
|   |   return inner(x) + 1
|   [string]show(i32: x)
|   |   return "int " + cstr(x)
|   [string]show(string: x)
|   |   return "string " + x
|   [T]same<T>(T: x)
|   |   return x
