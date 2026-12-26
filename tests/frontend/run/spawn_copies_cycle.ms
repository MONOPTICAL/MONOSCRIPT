// expect-output: 1 2 1 | 1 2 1
// expect-output: tree 7 7 | 0 0
// expect-output: map 3 3 | 1
// expect-output: shared true true
// expect-output: sent 5 5 | 1
// expect-output: list 200000
// Копия для другого потока: цикл ссылок заканчивается, общий объект остаётся общим, оригинал не меняется
[struct]Node
|   i32 value = 0
|   late Node next
|   array<Node> kids = []
|   map<string, Node> named = {}

[struct]Pair
|   array<i32> left = []
|   array<i32> right = []

[i32]ring(Node: a)
|   echo("ring " + a.value + a.next.value + a.next.next.value)
|   return a.next.next.value * 100 + a.next.value * 10 + a.value

[string]grow(Node: root)
|   // родитель внутри ребёнка это тот же root
|   root.kids[0].kids[0].value = 7
|   return cstr(root.value) + " " + root.kids[0].kids[0].value

[string]viaMap(Node: root)
|   root.named["me"].value = 3
|   return cstr(root.value) + " " + root.named["me"].named["me"].value

[i32]length(Node: head, i32: count)
|   Node at = head
|   i32 seen = 1
|   for i in range(count - 1)
|   |   at = at.next
|   |   seen += 1
|   return seen

[i32]main()
|   a ^= Node()
|   b ^= Node()
|   a.value = 1
|   b.value = 2
|   a.next = b
|   b.next = a
|   i32 r = wait(spawn([i32]() -> ring(a)))? else -1
|   echo(cstr(r % 10) + " " + (r / 10 % 10) + " " + (r / 100) + " | " + a.value + " " + b.value + " " + b.next.value)

|   root ^= Node()
|   child ^= Node()
|   push(root.kids, child)
|   push(child.kids, root)
|   echo("tree " + (wait(spawn([string]() -> grow(root)))? else "error") + " | " + root.value + " " + child.kids[0].value)

|   self_named ^= Node()
|   self_named.value = 1
|   self_named.named["me"] = self_named
|   echo("map " + (wait(spawn([string]() -> viaMap(self_named)))? else "error") + " | " + self_named.value)

|   p ^= Pair()
|   array<i32> common = [1]
|   p.left = common
|   p.right = common
|   t ^= spawn([string]():
|   |   push(p.left, 2)
|   |   return cstr(len(p.right) == 2) + " " + (len(common) == 2)
|   )
|   string both = wait(t)? else "error"
|   echo("shared " + both)

|   chan<Node> ch = chan(1)
|   loop ^= Node()
|   loop.value = 1
|   loop.next = loop
|   send(ch, loop)
|   Node got = recv(ch)
|   got.value = 5
|   echo("sent " + got.value + " " + got.next.value + " | " + loop.value)

|   // Длинный список: копия не должна уходить в рекурсию
|   head ^= Node()
|   for i in range(199999)
|   |   n ^= Node()
|   |   n.next = head
|   |   head = n
|   echo("list " + (wait(spawn([i32]() -> length(head, 200000)))? else -1))
|   return 0
