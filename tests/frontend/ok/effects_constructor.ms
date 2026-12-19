// expect: ok
[struct]Point
|   i32 x = 0
|   [void]init(i32: value)
|   |   self.x = value

[Point]makePoint(i32: x) @pure @effects()
|   return Point(x)

[i32]main()
|   return makePoint(0).x
