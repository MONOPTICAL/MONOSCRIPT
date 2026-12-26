// ошибка
[void]drop<T>(array<T>: a)
|   if len(a) > 0: pop(a)
[struct]B
|   array<string> items = ["a"]
[i32]main()
|   B b = B()
|   if len(b.items) != 1: return 0
|   drop(b.items)
|   return len(b.items[0])
