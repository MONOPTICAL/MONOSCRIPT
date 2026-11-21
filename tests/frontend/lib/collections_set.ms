// set<T> из mono.core.collections: раньше не собирался из-за [bool] вместо [i1]
// expect-output: 2 true false
// expect-output: 1 x
use
|> mono.core.collections

[i32]main()
|   set<i32> s = set()
|   s.add(1)
|   s.add(1)
|   s.add(2)
|   s.add(3)
|   s.remove(2)
|   echo("" + len(s.elements) + " " + s.contains(3) + " " + s.contains(2))
|   set<string> names = set()
|   names.add("x")
|   names.add("x")
|   echo("" + len(names.elements) + " " + names.elements[0])
|   return 0
