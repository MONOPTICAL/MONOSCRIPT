// Two values of any types: pair(1, "one") has first and second
[struct]pair<T, Q>
|   T first
|   Q second
|   
|   // pair(f, s) sets first to f and second to s
|   [void]init(T: f, Q: s)
|   |    self.first = f
|   |    self.second = s

// Unique values in the order they were added. add, contains and remove take O(1) on average
[struct]set<T>
|   map<T, i1> items
|
|   // An empty set
|   [void]init()
|   |   self.items = {}
|
|   // A set of the values of an array without repeats: set([1, 2, 2]) holds 1 and 2
|   [void]init(array<T>: elements)
|   |   self.items = {}
|   |   for e in elements
|   |   |   self.items[e] = true
|   
|   // Adds an element. An element that is already there changes nothing
|   [void]add(T: element)
|   |   self.items[element] = true
|
|   // Whether the set has the element
|   [i1]contains(T: element)
|   |   return has(self.items, element)
|   
|   // Removes the element. An absent element changes nothing
|   [void]remove(T: element)
|   |   if has(self.items, element)
|   |   |   del(self.items, element)
|
|   // The number of elements
|   [i32]len()
|   |   return len(self.items)
|
|   // The elements as a new array, in the order they were added
|   [array<T>]values()
|   |   array<T> result = []
|   |   for e in self.items
|   |   |   push(result, e)
|   |   return result
|
|   // A new set with the elements of both sets. O(n + m) on average, like the operations below
|   [set<T>]union(set<T>: other)
|   |   set<T> result = set()
|   |   for e in self.items
|   |   |   result.items[e] = true
|   |   for e in other.items
|   |   |   result.items[e] = true
|   |   return result
|
|   // A new set with the elements that are in both sets
|   [set<T>]intersection(set<T>: other)
|   |   set<T> result = set()
|   |   for e in self.items
|   |   |   if has(other.items, e): result.items[e] = true
|   |   return result
|
|   // A new set with the elements that are here but not in other
|   [set<T>]difference(set<T>: other)
|   |   set<T> result = set()
|   |   for e in self.items
|   |   |   if !has(other.items, e): result.items[e] = true
|   |   return result
|
|   // A new set with the elements that are in exactly one of the two sets
|   [set<T>]symmetricDifference(set<T>: other)
|   |   set<T> result = self.difference(other)
|   |   for e in other.items
|   |   |   if !has(self.items, e): result.items[e] = true
|   |   return result
|
|   // Whether every element of this set is also in other. An empty set is a subset of any set
|   [i1]isSubset(set<T>: other)
|   |   for e in self.items
|   |   |   if !has(other.items, e): return false
|   |   return true
|
|   // Whether both sets have the same elements in any order
|   [i1]equals(set<T>: other)
|   |   return len(self.items) == len(other.items) and self.isSubset(other)

// A queue with two ends. Adding and taking at either end is O(1) on average, at is O(1)
[struct]deque<T>
|   array<T> head = [] @private // начало очереди задом наперёд: первый элемент стоит последним
|   array<T> tail = [] @private
|
|   // The number of elements
|   [i32]len() @pure
|   |   return len(self.head) + len(self.tail)
|
|   // Adds a value at the end
|   [void]pushBack(T: value)
|   |   push(self.tail, value)
|
|   // Adds a value at the start
|   [void]pushFront(T: value)
|   |   push(self.head, value)
|
|   // Removes and returns the first element. An empty deque panics
|   [T]popFront()
|   |   if len(self.head) == 0: self.spread(self.tail, self.head)
|   |   if len(self.head) == 0: panic("deque is empty")
|   |   return pop(self.head)
|
|   // Removes and returns the last element. An empty deque panics
|   [T]popBack()
|   |   if len(self.tail) == 0: self.spread(self.head, self.tail)
|   |   if len(self.tail) == 0: panic("deque is empty")
|   |   return pop(self.tail)
|
|   // The element at index, counted from 0 at the start. A wrong index panics
|   [T]at(i32: index) @pure
|   |   if index < 0 or index >= self.len(): panic("deque: index out of bounds")
|   |   i32 first = len(self.head)
|   |   if index < first: return self.head[first - 1 - index]
|   |   return self.tail[index - first]
|
|   // The elements from first to last as a new array
|   [array<T>]values()
|   |   array<T> result = []
|   |   for i in range(self.len())
|   |   |   push(result, self.at(i))
|   |   return result
|
|   // Removes all elements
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

// A queue whose pop takes the value with the smallest priority. Equal priorities come out in the order they were added.
// To take the largest first, push the priority with a minus. push and pop are O(log n), the rest is O(1)
[struct]priorityQueue<T, P>
|   array<T> heap = [] @private
|   array<P> keys = [] @private
|   array<i64> turns = [] @private
|   i64 added = 0 @private
|
|   // The number of values
|   [i32]len() @pure
|   |   return len(self.heap)
|
|   // Adds a value with its priority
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
|   // Removes and returns the value with the smallest priority. An empty queue panics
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
|   // The value that pop would take now. An empty queue panics
|   [T]peek() @pure
|   |   if len(self.heap) == 0: panic("priorityQueue is empty")
|   |   return self.heap[0]
|
|   // The priority of the value that pop would take now. An empty queue panics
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
