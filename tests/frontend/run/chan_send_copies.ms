// expect-output: 1 2 1 2
// expect-output: 1 2
// expect-output: 3 3
// send кладёт в канал копию: массивы, map и структуры, со всем вложенным, в том числе рекурсивные структуры
[struct]Box
|   array<i32> items = []
|   map<string, array<i32>> named = {}

[struct]Node
|   i32 value = 0
|   array<Node> next = []

[i32]depth(Node: n)
|   if len(n.next) == 0: return 1
|   return 1 + depth(n.next[0])

[i32]main()
|   Box box = Box()
|   push(box.items, 1)
|   array<i32> inner = [5]
|   box.named["k"] = inner
|   chan<Box> c = chan(1)
|   send(c, box)
|   Box got = recv(c)
|   push(got.items, 2)
|   push(got.named["k"], 6)
|   echo(cstr(len(box.items)) + " " + cstr(len(got.items)) + " " + cstr(len(box.named["k"])) + " " + cstr(len(got.named["k"])))
|   array<array<i32>> nested = [[1], [2]]
|   chan<array<array<i32>>> cn = chan(1)
|   send(cn, nested)
|   array<array<i32>> gotNested = recv(cn)
|   push(gotNested[0], 7)
|   echo(cstr(len(nested[0])) + " " + cstr(len(gotNested[0])))
|   Node a = Node()
|   Node b = Node()
|   Node d = Node()
|   push(b.next, d)
|   push(a.next, b)
|   chan<Node> cl = chan(1)
|   send(cl, a)
|   Node copied = recv(cl)
|   copied.next[0].value = 42
|   echo(cstr(depth(copied)) + " " + cstr(depth(a) + b.value))
|   return 0
