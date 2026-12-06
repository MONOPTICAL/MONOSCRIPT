// set<T> из mono.core.collections поверх map: повтор не добавляется, remove отсутствующего ничего не делает
// expect-output: 2 true false
// expect-output: 1 x
// expect-output: 3 1 2
use
|> mono.core.collections

[i32]main()
|   set<i32> s = set()
|   s.add(1)
|   s.add(1)
|   s.add(2)
|   s.add(3)
|   s.remove(2)
|   s.remove(42)
|   echo("" + s.len() + " " + s.contains(3) + " " + s.contains(2))
|   set<string> names = set()
|   names.add("x")
|   names.add("x")
|   echo("" + names.len() + " " + names.values()[0])
|   set<i64> order = set()
|   order.add(3)
|   order.add(1)
|   order.add(3)
|   order.add(2)
|   string out = ""
|   for v in order.values()
|   |   if len(out) > 0: out = out + " "
|   |   out = out + v
|   echo(out)
|   return 0
