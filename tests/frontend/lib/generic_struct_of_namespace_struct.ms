// expect-output: 0 4 Box<main.L>
// Структура из namespace и локальная подходят шаблону. Раньше было Unknown type
use mono.json
[struct]Box<T>
|   array<T> v = []
[Box<json.Value>]make()
|   return Box()
[i32]main()
|   [struct]L
|   |   i32 x = 4
|   Box<L> b = Box()
|   push(b.v, L())
|   echo(cstr(len(make().v)) + " " + b.v[0].x + " " + typeof(b))
|   return 0
