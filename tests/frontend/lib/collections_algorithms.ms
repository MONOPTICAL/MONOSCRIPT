// expect-output: ok
// Сортировки, поиск и очереди сверяются с простыми моделями на случайных данных
use mono.core.strings, mono.core.arrays, mono.core.maps, mono.core.collections, mono.random, mono.tests
[struct]P
|   i32 key = 0
|   i32 place = 0
|   [void]init(i32: k, i32: p)
|   |   self.key = k
|   |   self.place = p
[void]sorts(random.Generator: g)
|   for n in range(0, 120)
|   |   array<P> ps = []
|   |   array<i32> plain = []
|   |   for i in range(n)
|   |   |   P p = P(g.int(0, 20), i)
|   |   |   push(ps, p)
|   |   |   push(plain, p.key)
|   |   array<P> qs = copy(ps)
|   |   arrays.sortBy(ps, [i32](P: p) -> p.key)
|   |   arrays.sortWith(qs, [i1](P: a, P: b) -> a.key < b.key)
|   |   arrays.sort(plain)
|   |   for i in range(n)
|   |   |   assert_eq(ps[i].key, plain[i])
|   |   |   assert_eq(ps[i].place, qs[i].place)
|   |   |   if i > 0 and ps[i].key == ps[i - 1].key: assert(ps[i].place > ps[i - 1].place)
|   |   for v in range(-1, 21)
|   |   |   assert_eq(arrays.binarySearch(plain, v), arrays.indexOf(plain, v))
|   |   |   assert_eq(arrays.upperBound(plain, v) - arrays.lowerBound(plain, v), arrays.count(plain, v))
[void]queues(random.Generator: g)
|   deque<i32> d = deque()
|   array<i32> model = []
|   priorityQueue<string, i32> pq = priorityQueue()
|   for step in range(12000)
|   |   i32 what = g.int(0, 4)
|   |   if step % 4000 > 2500: what = 2 + what % 2
|   |   if what == 0
|   |   |   d.pushBack(step)
|   |   |   push(model, step)
|   |   if what == 1
|   |   |   d.pushFront(step)
|   |   |   arrays.insert(model, 0, step)
|   |   if what == 2 and len(model) > 0
|   |   |   assert_eq(d.popFront(), model[0])
|   |   |   arrays.removeAt(model, 0)
|   |   if what == 3 and len(model) > 0: assert_eq(d.popBack(), pop(model))
|   |   assert_eq(d.len(), len(model))
|   |   if len(model) > 0
|   |   |   i32 k = g.int(0, len(model))
|   |   |   assert_eq(d.at(k), model[k])
|   assert_eq(len(d.values()), len(model))
|   pq.push("b1", 2)
|   pq.push("a", 1)
|   pq.push("b2", 2)
|   pq.push("c", 3)
|   pq.push("b3", 2)
|   assert_eq(pq.peek() + pq.peekPriority(), "a1")
|   string order = ""
|   while pq.len() > 0
|   |   order += pq.pop()
|   assert_eq(order, "ab1b2b3c")
|   priorityQueue<i32, i32> big = priorityQueue()
|   array<i32> all = []
|   for i in range(3000)
|   |   i32 x = g.int(-500, 500)
|   |   big.push(x, x)
|   |   push(all, x)
|   arrays.sort(all)
|   for x in all
|   |   assert_eq(big.pop(), x)
[i32]main()
|   random.Generator g = random.Generator(7)
|   sorts(g)
|   queues(g)
|   set<i32> a = set([1, 2, 2, 3])
|   set<i32> b = set([3, 4])
|   assert_eq(a.len(), 3)
|   assert_eq(a.union(b).len(), 4)
|   assert_eq(a.intersection(b).values()[0], 3)
|   assert_eq(a.difference(b).len(), 2)
|   assert_eq(a.symmetricDifference(b).len(), 3)
|   assert(a.intersection(b).isSubset(b))
|   assert_eq(a.equals(b), false)
|   set<i32> c = set([3, 2, 1])
|   assert(a.equals(c))
|   map<string, i32> m = {"b": 2, "a": 1}
|   assert_eq(maps.sortedKeys(m)[0], "a")
|   assert_eq(maps.fold(m, "", [string](string: s, string: k, i32: v) -> s + k + v), "b2a1")
|   assert_eq(arrays.fold([1, 2, 3], 0, [i32](i32: s, i32: x) -> s * 10 + x), 123)
|   map<i1, array<i32>> groups = arrays.groupBy([1, 2, 3, 4, 5], [i1](i32: x) -> x % 2 == 0)
|   assert_eq(len(groups[true]), 2)
|   assert_eq(arrays.indexWhere([1, 5, 9], [i1](i32: x) -> x > 4), 1)
|   assert_eq(arrays.any([1, 5, 9], [i1](i32: x) -> x > 9), false)
|   assert_eq(arrays.all([1, 5, 9], [i1](i32: x) -> x > 0), true)
|   array<f64> blank = []
|   assert_eq(arrays.lowerBound(blank, 1.0), 0)
|   array<string> words = ["b", "a", "c"]
|   arrays.sortBy(words, [string](string: w) -> w)
|   assert_eq(strings.join(words, "-"), "a-b-c")
|   assert_eq(strings.join(strings.split("x,,y", ","), ","), "x,,y")
|   deque<i32> empty = deque()
|   attempt
|   |   _ ^= empty.popFront()
|   |   echo("no panic")
|   panic info
|   |   assert_eq(info.message, "deque is empty")
|   echo("ok")
|   return 0
