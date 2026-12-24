// expect-output: P 100 from a 1 a.P 1 i32 a.P i32
// expect-output: from a 1
// Перегрузка различает P и a.P
[struct]P
|   i32 x = 100
[namespace]a
|   [struct]P
|   |   i32 x = 1
|   |   [string]who(P: o)
|   |   |   return "a.P"
|   |   [string]who(i32: o)
|   |   |   return "i32"
|   [string]show(P: p)
|   |   return "a.P " + p.x
|   [string]show(i32: p)
|   |   return "i32"
[string]show(P: p)
|   return "P " + p.x
[string]show(a.P: p)
|   return "from a " + p.x
[i32]main()
|   echo(show(P()) + " " + show(a.P()) + " " + a.show(a.P()) + " " + a.show(1) + " " + a.P().who(a.P()) + " " + a.P().who(2))
|   func<a.P, string> f = [string](a.P: q) -> show(q)
|   echo(f(a.P()))
|   return 0
