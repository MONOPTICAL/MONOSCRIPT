// expect-output: b.txt
// expect-output: mine 0 mine
// expect-output: sum 7
// Свои substr, len и scat важнее встроенных только в своей программе: std и сложение строк зовут встроенные
use
|> mono.core.path

[string]substr(string: s, i32: a, i32: b)
|   return "mine"

[i32]len(string: s)
|   return 0

[string]scat(string: a, string: b)
|   return "mine"

[i32]main()
|   echo(path.basename("/a/b.txt"))
|   echo(substr("abc", 0, 1) + " " + len("abc") + " " + scat("a", "b"))
|   echo("sum " + (3 + 4))
|   return 0
