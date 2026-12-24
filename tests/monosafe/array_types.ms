// Массивы разных типов не могут быть одним массивом: push в один не меняет длину другого
[namespace]shop
|   [struct]Item
|   |   i32 price = 0
|
|   [struct]Cart
|   |   array<string> names = []
|   |   array<Item> items = []
|   |
|   |   [void]add(string: name, Item: item)
|   |   |   if len(self.names) != len(self.items) or len(self.names) >= 2147483647: panic("cart is broken")
|   |   |   push(self.names, name)
|   |   |   push(self.items, item)
|   |
|   |   [void]drop()
|   |   |   if len(self.names) != len(self.items) or len(self.names) == 0: return null
|   |   |   pop(self.names)
|   |   |   pop(self.items)

[i32]first(array<i32>: a, array<u32>: b)
|   if len(a) == 0 or len(b) == 0: return 0
|   pop(b)
|   return a[0]

[i32]main()
|   shop.Cart cart = shop.Cart()
|   cart.add("tea", shop.Item())
|   cart.drop()
|   echo(cstr(first([7], [1->u32])))
|   return 0
