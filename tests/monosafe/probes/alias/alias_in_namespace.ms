// ошибка
[namespace]shop
|   [struct]Item
|   |   i32 price = 0
|   [array<Item>]id(array<Item>: a)
|   |   return a
|   [i32]f()
|   |   array<Item> a = [Item()]
|   |   array<shop.Item> b = id(a)
|   |   if len(b) != 1: return 0
|   |   pop(a)
|   |   return b[0].price
[i32]main()
|   return shop.f()
