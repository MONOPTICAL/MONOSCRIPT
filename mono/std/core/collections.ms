[struct]pair<T, Q>
|   T first
|   Q second
|   
|   [void]init(T: f, Q: s)
|   |    self.first = f
|   |    self.second = s

[struct]set<T>
|   map<T, i1> items
|
|   [void]init()
|   |   self.items = {}
|
|   // set<i32> s = set([1, 2, 2]) держит 1 и 2
|   [void]init(array<T>: elements)
|   |   self.items = {}
|   |   for e in elements
|   |   |   self.items[e] = true
|   
|   [void]add(T: element)
|   |   self.items[element] = true
|
|   [i1]contains(T: element)
|   |   return has(self.items, element)
|   
|   // Удаление отсутствующего элемента ничего не делает
|   [void]remove(T: element)
|   |   if has(self.items, element)
|   |   |   del(self.items, element)
|
|   [i32]len()
|   |   return len(self.items)
|
|   [array<T>]values()
|   |   array<T> result = []
|   |   for e in self.items
|   |   |   push(result, e)
|   |   return result
|
|   // Операции ниже дают новое множество и не меняют эти два. Каждая за O(n + m) в среднем
|   [set<T>]union(set<T>: other)
|   |   set<T> result = set()
|   |   for e in self.items
|   |   |   result.items[e] = true
|   |   for e in other.items
|   |   |   result.items[e] = true
|   |   return result
|
|   // Есть в обоих
|   [set<T>]intersection(set<T>: other)
|   |   set<T> result = set()
|   |   for e in self.items
|   |   |   if has(other.items, e): result.items[e] = true
|   |   return result
|
|   // Есть здесь, но нет в other
|   [set<T>]difference(set<T>: other)
|   |   set<T> result = set()
|   |   for e in self.items
|   |   |   if !has(other.items, e): result.items[e] = true
|   |   return result
|
|   // Есть ровно в одном из двух
|   [set<T>]symmetricDifference(set<T>: other)
|   |   set<T> result = self.difference(other)
|   |   for e in other.items
|   |   |   if !has(self.items, e): result.items[e] = true
|   |   return result
|
|   // Все элементы есть и в other. Пустое множество входит в любое
|   [i1]isSubset(set<T>: other)
|   |   for e in self.items
|   |   |   if !has(other.items, e): return false
|   |   return true
|
|   // Одни и те же элементы, порядок не важен
|   [i1]equals(set<T>: other)
|   |   return len(self.items) == len(other.items) and self.isSubset(other)

// Очередь с двумя концами. Добавить и забрать с любого конца O(1) в среднем, at за O(1)
[struct]deque<T>
|   array<T> head = [] @private // начало очереди задом наперёд: первый элемент стоит последним
|   array<T> tail = [] @private
|
|   [i32]len() @pure
|   |   return len(self.head) + len(self.tail)
|
|   [void]pushBack(T: value)
|   |   push(self.tail, value)
|
|   [void]pushFront(T: value)
|   |   push(self.head, value)
|
|   // Забирает первый элемент. На пустой очереди паника, как у pop
|   [T]popFront()
|   |   if len(self.head) == 0: self.spread(self.tail, self.head)
|   |   if len(self.head) == 0: panic("deque is empty")
|   |   return pop(self.head)
|
|   [T]popBack()
|   |   if len(self.tail) == 0: self.spread(self.head, self.tail)
|   |   if len(self.tail) == 0: panic("deque is empty")
|   |   return pop(self.tail)
|
|   // Элемент с начала, счёт от 0. Неверный индекс даёт панику
|   [T]at(i32: index) @pure
|   |   if index < 0 or index >= self.len(): panic("deque: index out of bounds")
|   |   i32 first = len(self.head)
|   |   if index < first: return self.head[first - 1 - index]
|   |   return self.tail[index - first]
|
|   [array<T>]values()
|   |   array<T> result = []
|   |   for i in range(self.len())
|   |   |   push(result, self.at(i))
|   |   return result
|
|   [void]clear()
|   |   self.head = []
|   |   self.tail = []
|
|   // Одна половина пуста: переносит в неё дальнюю половину другой. Ровно половину, поэтому следующий
|   // перенос будет только после стольких же операций, с какого конца ни забирай
|   [void]spread(array<T>: from, array<T>: to) @private
|   |   i32 moved = (len(from) + 1) / 2
|   |   for i in range(moved)
|   |   |   push(to, from[moved - 1 - i])
|   |   for i in range(len(from) - moved)
|   |   |   from[i] = from[i + moved]
|   |   for i in range(moved)
|   |   |   _ ^= pop(from)

// Очередь с приоритетом: pop забирает значение с самым маленьким приоритетом, равные выходят в порядке добавления.
// Чтобы первым шёл самый большой, добавляй приоритет с минусом. push и pop за O(log n), остальное за O(1)
[struct]priorityQueue<T, P>
|   array<T> heap = [] @private
|   array<P> keys = [] @private
|   array<i64> turns = [] @private
|   i64 added = 0 @private
|
|   [i32]len() @pure
|   |   return len(self.heap)
|
|   [void]push(T: value, P: priority)
|   |   push(self.heap, value)
|   |   push(self.keys, priority)
|   |   push(self.turns, self.added)
|   |   self.added += 1
|   |   i32 i = len(self.heap) - 1
|   |   while i > 0
|   |   |   i32 parent = (i - 1) / 2
|   |   |   if !self.before(i, parent): break
|   |   |   self.swap(i, parent)
|   |   |   i = parent
|
|   // На пустой очереди паника, как у pop
|   [T]pop()
|   |   if len(self.heap) == 0: panic("priorityQueue is empty")
|   |   self.swap(0, len(self.heap) - 1)
|   |   T value = pop(self.heap)
|   |   _ ^= pop(self.keys)
|   |   _ ^= pop(self.turns)
|   |   i32 i = 0
|   |   while true
|   |   |   i32 least = i
|   |   |   for child in range(i * 2 + 1, i * 2 + 3)
|   |   |   |   if child < len(self.heap) and self.before(child, least): least = child
|   |   |   if least == i: break
|   |   |   self.swap(i, least)
|   |   |   i = least
|   |   return value
|
|   // Значение и приоритет, которые pop забрал бы сейчас. На пустой очереди паника
|   [T]peek() @pure
|   |   if len(self.heap) == 0: panic("priorityQueue is empty")
|   |   return self.heap[0]
|
|   [P]peekPriority() @pure
|   |   if len(self.keys) == 0: panic("priorityQueue is empty")
|   |   return self.keys[0]
|
|   [i1]before(i32: a, i32: b) @pure @private
|   |   if self.keys[a] < self.keys[b]: return true
|   |   if self.keys[b] < self.keys[a]: return false
|   |   return self.turns[a] < self.turns[b]
|
|   [void]swap(i32: a, i32: b) @private
|   |   T value = self.heap[a]
|   |   self.heap[a] = self.heap[b]
|   |   self.heap[b] = value
|   |   P key = self.keys[a]
|   |   self.keys[a] = self.keys[b]
|   |   self.keys[b] = key
|   |   i64 turn = self.turns[a]
|   |   self.turns[a] = self.turns[b]
|   |   self.turns[b] = turn
