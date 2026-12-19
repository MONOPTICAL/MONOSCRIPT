// expect: ok
[map<i32, func<i32, i32>>]buildOps()
|   map<i32, func<i32, i32>> t = {}
|   t[1] = [i32](i32: n) -> n + 1
|   t[2] = [i32](i32: n) -> n * 2
|   return t

[struct]Machine
|   map<i32, func<i32, i32>> ops = buildOps()
|   [i32]run(i32: index) @effects()
|   |   return self.ops[index](1)

[i32]main()
|   Machine vm = Machine()
|   return vm.run(1)
