// expect-error: The func value expects 1 arguments, got 0
[i32]main()
|   map<string, func<i32, i32>> table = {"inc": [i32](i32: x) -> x + 1}
|   return table["inc"]()
