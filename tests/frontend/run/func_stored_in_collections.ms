// expect-output: 8 14 12
// expect-output: 8
// expect-output: 2
// expect-output: 200
// expect-output: 11
// Функции хранятся в map, массиве и поле структуры; вызывают их через локальную func<...>, сборщик их не теряет
[struct]Handler
|   string name = "h"
|   func<i32, i32> run = [i32](i32: x) -> x + 1

[i32]triple(i32: x)
|   return x * 3

[i32]main()
|   i32 k = 10
|   map<string, func<i32, i32>> table = {}
|   table["dbl"] = [i32](i32: x) -> x * 2
|   table["addk"] = [i32](i32: x) -> x + k
|   table["triple"] = triple
|   func<i32, i32> f = table["dbl"]
|   func<i32, i32> g = table["addk"]
|   func<i32, i32> t = table["triple"]
|   echo(cstr(f(4)) + " " + cstr(g(4)) + " " + cstr(t(4)))
|   array<func<i32, i32>> list = []
|   push(list, [i32](i32: x) -> x - 1)
|   push(list, f)
|   i32 acc = 5
|   for step in list
|   |   acc = step(acc)
|   echo(cstr(acc))
|   Handler h = Handler()
|   func<i32, i32> r = h.run
|   echo(cstr(r(1)))
|   h.run = [i32](i32: x) -> x * 100
|   func<i32, i32> r2 = h.run
|   echo(cstr(r2(2)))
|   gc_collect()
|   func<i32, i32> again = table["addk"]
|   echo(cstr(again(1)))
|   return 0
