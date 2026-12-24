// ошибка
[namespace]q
|   [struct]V
|   |   i32 n = 0
|   [struct]Box
|   |   array<V> items = []
|   [void]drop(Box: b)
|   |   if len(b.items) > 0: pop(b.items)
[i32]main()
|   q.Box b = q.Box()
|   push(b.items, q.V())
|   if len(b.items) != 1: return 0
|   q.drop(b)
|   return b.items[0].n
