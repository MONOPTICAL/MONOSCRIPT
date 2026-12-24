// expect-output: 1 b
// expect-output: 0 1
// expect-output: 1 w
// expect-output: fn 7
// expect-output: 1 two two
// P в соседних блоках это разные структуры. Раньше вторая затирала первую: map::at или чужое значение
[namespace]f
|   [struct]P
|   |   i32 x = 7

[string]f()
|   [struct]P
|   |   string x = "fn"
|   return P().x

[T]same<T>(T: x)
|   return x

[i32]main()
|   string out = ""
|   if 1 == 1
|   |   [struct]P
|   |   |   i32 x = 1
|   |   p ^= P()
|   |   out = cstr(p.x)
|   if 1 == 1
|   |   [struct]P
|   |   |   string y = "b"
|   |   P p = P()
|   |   echo(out + " " + p.y)
|   out = ""
|   for i in range(2)
|   |   if i == 0
|   |   |   [struct]P
|   |   |   |   i32 x = 0
|   |   |   out += P().x
|   |   else
|   |   |   [struct]P
|   |   |   |   f64 pad = 0.5
|   |   |   |   i64 x = 1
|   |   |   out += " " + P().x
|   echo(out)
|   while 1 == 1
|   |   [struct]P
|   |   |   i32 n = 1
|   |   |   array<P> kids = []
|   |   P p = P()
|   |   push(p.kids, P())
|   |   out = cstr(p.kids[0].n)
|   |   break
|   while 1 == 1
|   |   [struct]P
|   |   |   string s = "w"
|   |   map<string, P> m = {"k": P()}
|   |   echo(out + " " + m["k"].s)
|   |   break
|   echo(f() + " " + f.P().x)
|   if 1 == 1
|   |   [struct]P
|   |   |   i32 x = 1
|   |   out = cstr(same(P()).x)
|   if 1 == 1
|   |   [struct]P
|   |   |   string x = "two"
|   |   xs ^= [P(), P()]
|   |   echo(out + " " + same(P()).x + " " + xs[1].x)
|   return 0
