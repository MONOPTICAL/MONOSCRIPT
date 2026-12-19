// expect-output: ok
use
|> mono.tests

[struct]Item
|   i32 id = 0
|   [void]init()
|   |   self.id = 7

[i32]main()
|   array<string> names = make<string>(2)
|   assert_eq(names[0], "")
|   names[1] = "old"
|   resize(names, 1)
|   resize(names, 2)
|   assert_eq(names[1], "")
|   array<array<i32>> rows = make<array<i32>>(2)
|   push(rows[0], 9)
|   reserve(rows, 32)
|   resize(rows, 3)
|   gc_collect()
|   assert_eq(rows[0][0], 9)
|   assert_eq(len(rows[1]), 0)
|   assert_eq(len(rows[2]), 0)
|   array<map<string,i32>> maps = make<map<string,i32>>(2)
|   maps[0]["x"] = 10
|   assert(!has(maps[1], "x"))
|   array<Item> items = make<Item>(2)
|   items[0].id = 42
|   resize(items, 5)
|   assert_eq(items[0].id, 42)
|   assert_eq(items[1].id, 7)
|   assert_eq(items[4].id, 7)
|   echo("ok")
|   return 0
