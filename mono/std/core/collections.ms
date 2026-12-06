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
