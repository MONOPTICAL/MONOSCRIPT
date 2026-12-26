// ошибка
[struct]Stack<T>
|   array<T> items = []
[i32]main()
|   Stack<i32> s = Stack()
|   push(s.items, 1)
|   Stack<i32> t = s
|   if len(t.items) != 1: return 0
|   pop(s.items)
|   return t.items[0]
