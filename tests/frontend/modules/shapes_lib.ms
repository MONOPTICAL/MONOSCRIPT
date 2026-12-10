// Вспомогательный модуль для enum_in_namespace_module: enum shapes.Kind внутри namespace
[namespace]shapes
|   [enum]Kind
|   |   Circle
|   |   Square = 5
|   |   Line
|
|   [struct]Shape
|   |   Kind kind = Kind.Square
|   |   f64 size = 1.0
|
|   [string]name(Kind: k)
|   |   if k == Kind.Circle: return "circle"
|   |   if k == shapes.Kind.Square: return "square"
|   |   return "line"
|
|   [Shape]make(Kind: k)
|   |   Shape s = Shape()
|   |   s.kind = k
|   |   return s
