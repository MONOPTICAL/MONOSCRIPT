// Многострочные строки \\: после =, на строке оператора, аргументом вызова, в массиве, пустая строка внутри,
// кавычки и обратные слеши как есть, пробелы в конце строки сохраняются, перевода строки в конце нет
// expect-output: SELECT name, age
// expect-output: FROM users
// expect-output: WHERE age > 18 AND name != "root" -- \n \d+ C:\path
// expect-output: usage: app [options]
// expect-output:   -v    verbose
// expect-output: 
// expect-output:   -h    help   |
// expect-output: {"port":8080,"hosts":["a","b"]}
// expect-output: [one
// expect-output: two]
// expect-output: 2
// expect-output: just one "line" 15
// expect-output: <>
// expect-output: nested
// expect-output: block
use
|> mono.json

[string]wrap(string: s)
|   return "[" + s + "]"

[i32]main()
|   string query =
|   |   \\SELECT name, age
|   |   \\FROM users
|   |   \\WHERE age > 18 AND name != "root" -- \n \d+ C:\path
|   echo(query)
|   string help = \\usage: app [options]
|   |   \\  -v    verbose
|   |   \\
|   |   \\  -h    help   
|   echo(help + "|")
|   json.Value cfg = json.parse(
|   |   \\{
|   |   \\  "port": 8080,
|   |   \\  "hosts": ["a", "b"]
|   |   \\}
|   )? else json.nullValue()
|   echo(json.stringify(cfg))
|   echo(wrap(
|   |   \\one
|   |   \\two
|   ))
|   array<string> parts = [
|   |   \\a
|   ,
|   |   \\b
|   ]
|   echo(cstr(len(parts)))
|   string single = \\just one "line"
|   echo(single + " " + cstr(len(single)))
|   string empty = \\
|   echo("<" + empty + ">")
|   if len(query) > 0
|   |   string inner =
|   |   |   \\nested
|   |   |   \\block
|   |   echo(inner)
|   return 0
