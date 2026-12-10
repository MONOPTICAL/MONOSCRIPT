// Маленький массив лежит одним блоком с заголовком; после роста данные переезжают в отдельный блок.
// Сборка мусора не должна терять ни встроенные, ни переехавшие элементы
// expect-output: 2 a b
// expect-output: 5 a e
// expect-output: 3 30
// expect-output: 17 16
// expect-output: 1 2 3 4
// expect-output: 3 x z
// expect-output: 131071
[struct]Node
|   array<Node> kids = []

[Node]make(i32: depth)
|   Node n = Node()
|   if depth > 0
|   |   push(n.kids, make(depth - 1))
|   |   push(n.kids, make(depth - 1))
|   return n

[i32]count(Node: n)
|   i32 c = 1
|   for k in n.kids
|   |   c = c + count(k)
|   return c

[i32]main()
|   array<string> s = []
|   push(s, "a")
|   push(s, "" + 'b')
|   gc_collect()
|   echo("" + len(s) + " " + s[0] + " " + s[1])
|   push(s, "c")
|   push(s, "d")
|   push(s, "e")
|   gc_collect()
|   echo("" + len(s) + " " + s[0] + " " + s[4])
|
|   array<i64> n = [10, 20, 30]
|   gc_collect()
|   echo("" + len(n) + " " + n[2])
|
|   array<i8> bytes = []
|   for i in range(17)
|   |   push(bytes, i->i8)
|   echo("" + len(bytes) + " " + bytes[16])
|
|   array<i32> q = []
|   push(q, 1)
|   push(q, 2)
|   push(q, 3)
|   push(q, 4)
|   echo("" + q[0] + " " + q[1] + " " + q[2] + " " + q[3])
|
|   array<string> lit = ["x", "y", "z"]
|   array<string> c = copy(lit)
|   gc_collect()
|   echo("" + len(c) + " " + c[0] + " " + c[2])
|
|   Node root = make(16)
|   gc_collect()
|   echo("" + count(root))
|   return 0
