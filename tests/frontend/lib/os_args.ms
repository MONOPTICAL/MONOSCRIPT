// args: first --flag 42
// expect-output: 3
// expect-output: [first]
// expect-output: [--flag]
// expect-output: [42]
// Аргументы после файла достаются программе без её имени, и в JIT, и в собранном файле
use
|> mono.core.os

[i32]main()
|   array<string> args = os.args()
|   echo(cstr(len(args)))
|   for a in args
|   |   echo("[" + a + "]")
|   return 0
