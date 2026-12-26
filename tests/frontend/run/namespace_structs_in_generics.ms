// expect-output: 100 1 1 100 101 1
// expect-output: Box<P> Box<a.P>
// Подставленная в шаблон P остаётся той же P, хотя тело копии живёт в namespace со своей P
[struct]P
|   i32 x = 100
[struct]Box<T>
|   array<T> v = []
|   [T]first()
|   |   return self.v[0]
[namespace]a
|   [struct]P
|   |   i32 x = 1
|   [T]same<T>(T: x)
|   |   T y = x
|   |   zs ^= [y]
|   |   return zs[0]
|   [Box<P>]box()
|   |   Box<P> b = Box()
|   |   push(b.v, P())
|   |   return b
|   [P]mk<T>(T: x)
|   |   return P()
[P]top()
|   return P()
[namespace]c
|   [struct]P
|   |   i32 x = 7
|   [i32]useTop()
|   |   xs ^= [top()]
|   |   ys ^= [a.P()]
|   |   return xs[0].x + ys[0].x
[i32]main()
|   Box<P> b = Box()
|   push(b.v, P())
|   echo(cstr(a.same(P()).x) + " " + a.same(a.P()).x + " " + a.box().first().x + " " + b.first().x + " " + c.useTop() + " " + a.mk(1).x)
|   echo(typeof(b) + " " + typeof(a.box()))
|   return 0
