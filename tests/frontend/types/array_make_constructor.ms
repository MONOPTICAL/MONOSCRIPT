// expect-error: no default value for Item
[struct]Item
|   i32 id = 0
|   [void]init(i32: id)
|   |   self.id = id

[i32]main()
|   array<Item> items = make<Item>(1)
|   return 0
