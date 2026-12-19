// expect-error: undeclared effect 'io.stdout'
[map<i32, func<void>>]buildOps()
|   map<i32, func<void>> t = {}
|   t[1] = [void]() -> echo("called")
|   return t

[struct]Machine
|   map<i32, func<void>> ops = buildOps()
|   [void]run(i32: index) @effects()
|   |   self.ops[index]()

[i32]main()
|   return 0
