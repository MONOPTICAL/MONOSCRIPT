// expect-output: 100 2 b 2 b 1 1 1
// expect-output: P a.P array<b.P> result<a.P>
// P, a.P и b.P это три разные структуры. Внутри namespace короткое P это своя, даже выше объявления
[struct]P
|   i32 x = 100
|   [i32]get()
|   |   return self.x
[namespace]a
|   [i32]early()
|   |   return P().get()
|   [struct]P
|   |   i32 x = 1
|   |   array<P> kids = []
|   |   [i32]get()
|   |   |   return self.x
|   |   [P]next()
|   |   |   P n = P()
|   |   |   n.x = self.x + 1
|   |   |   return n
|   [P]make()
|   |   return P()
|   [result<P>]safe()
|   |   return ok(P())
[namespace]b
|   [struct]P
|   |   string s = "b"
|   |   [string]get()
|   |   |   return self.s
|   [P]make()
|   |   return P()
[i32]main()
|   P p = P()
|   a.P q = a.make()
|   push(q.kids, a.P())
|   b.P r = b.P()
|   array<a.P> xs = [q.next(), a.P()]
|   map<string, b.P> m = {"k": r}
|   echo(cstr(p.get()) + " " + q.next().get() + " " + r.get() + " " + xs[0].x + " " + m["k"].s + " " + a.early() + " " + a.safe().value.x + " " + q.kids[0].get())
|   ys ^= [b.make()]
|   echo(typeof(p) + " " + typeof(q) + " " + typeof(ys) + " " + typeof(a.safe()))
|   return 0
