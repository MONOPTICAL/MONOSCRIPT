[namespace]tools
|   const i32 LIMIT = 5
|   [enum]Mode
|   |   Off
|   |   On
|   [struct]Item
|   |   i32 x = 3
|   |   [i32]twice()
|   |   |   return self.x * 2
|   [i32]half(i32: x)
|   |   return hidden(x) / 2
|   [i32]hidden(i32: x) @private
|   |   return x
|   [i32]over(i32: x) @private
|   |   return x
|   [i32]over(string: x)
|   |   return len(x)
|   [T]same<T>(T: x)
|   |   return inner(x)
|   [T]inner<T>(T: x) @private
|   |   return x
