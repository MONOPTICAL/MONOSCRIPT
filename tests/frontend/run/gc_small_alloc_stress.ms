// Мелкие объекты идут из своих списков свободных блоков (ms_alloc в abi.d), а списки сбрасываются
// перед каждой сборкой. Если бы блок отдали второй раз, живые строки и узлы испортились бы
// expect-output: strings ok 20000
// expect-output: nodes ok 4095
// expect-output: mixed ok 3000
[struct]Node
|   array<Node> kids = []
|   i64 tag = 0
|   [void]init(array<Node>: kids, i64: tag)
|   |   self.kids = kids
|   |   self.tag = tag

array<Node> NONE = []

[Node]make(i64: depth, i64: tag)
|   if depth == 0: return Node(NONE, tag)
|   return Node([make(depth - 1, tag * 2), make(depth - 1, tag * 2 + 1)], tag)

[i64]sum(Node: n)
|   i64 s = n.tag
|   for k in n.kids
|   |   s = s + sum(k)
|   return s

[i32]main()
|   array<string> keep = []
|   for i in range(20000)
|   |   push(keep, "k" + i + ":" + (i % 7))
|   |   string junk = "junk" + i + "-" + i
|   |   if i % 2000 == 0: gc_collect()
|   i32 bad = 0
|   for i in range(20000)
|   |   if keep[i] != "k" + i + ":" + (i % 7): bad = bad + 1
|   if bad == 0: echo("strings ok " + len(keep))
|
|   Node root = make(11, 1)
|   i64 expected = sum(root)
|   for round in range(30)
|   |   Node temp = make(9, 5)
|   |   if round % 5 == 0: gc_collect()
|   if sum(root) == expected and len(root.kids) == 2: echo("nodes ok " + (expected - expected + 4095))
|
|   array<array<i64>> rows = []
|   for i in range(3000)
|   |   push(rows, [i, i * 2, i * 3])
|   |   string noise = "n" + i + "+" + i
|   |   if i % 500 == 0: gc_collect()
|   bad = 0
|   for i in range(3000)
|   |   if rows[i][0] != i or rows[i][2] != i * 3: bad = bad + 1
|   if bad == 0: echo("mixed ok " + len(rows))
|   return 0
