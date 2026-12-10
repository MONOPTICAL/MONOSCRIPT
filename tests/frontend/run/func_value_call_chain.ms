// expect-output: 7
// expect-output: 6
// expect-output: 7
// expect-output: v6
// Результат вызова func из коллекции или поля идёт дальше по цепочке: .x, [i], ещё один вызов
[struct]P
|   i32 x = 7
|   func<i32, P> mk = [P](i32: v) -> P()

[P]makeP(i32: v)
|   return P()

[array<i32>]pair(i32: v)
|   return [v, v + 1]

[i32]main()
|   map<string, func<i32, P>> t = {"p": makeP}
|   array<func<i32, array<i32>>> fs = [pair]
|   echo(cstr(t["p"](1).x))
|   echo(cstr(fs[0](5)[1]))
|   echo(cstr(t["p"](1).mk(3).x))
|   echo("v" + fs[0](5)[1])
|   return 0
