// expect-output: 1
// expect-output: 332
// expect-output: 1
// expect-output: 22
// expect-output: 1
[struct]Node
|   array<i32> items = []
|   func<i32> f = [i32]() -> 0
[void]main()
|   Node n = Node()
|   n.f = [i32]():
|   |   push(n.items, 1)
|   |   return len(n.items)
|   echo(cstr(n.f()))
|   task<i32> t = spawn([i32]() -> n.f() + n.f() * 10 + len(n.items) * 100)
|   echo(cstr(wait(t).value))
|   echo(cstr(len(n.items)))
|   chan<Node> c = chan(1)
|   send(c, n)
|   Node m = recv(c)
|   echo(cstr(m.f() + len(m.items) * 10))
|   echo(cstr(len(n.items)))
