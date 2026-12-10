// Предел вложенности: 512 по умолчанию, свой через parseWith
// expect-output: 2 nesting is deeper than 512
// expect-output: 600
// expect-output: 2 3
use
|> mono.json

[i32]main()
|   string deep = ""
|   for i in range(600)
|   |   deep = deep + "["
|   for i in range(600)
|   |   deep = deep + "]"
|   result<json.Value> r = json.parse(deep)
|   echo(cstr(r.code) + " " + split(r.error, ": ")[2])
|   json.Value v = json.parseWith(deep, 1000)? else: echo(error.error); return 1
|   i32 depth = 0
|   json.Value cur = v
|   while cur.len() > 0
|   |   depth = depth + 1
|   |   cur = cur.items[0]
|   echo(cstr(depth + 1))
|   json.Value list = json.parse("[1]")? else: echo(error.error); return 1
|   result<json.Value> missing = list.at(5)
|   result<json.Value> wrong = list.get("a")
|   result<string> notText = list.asString()
|   echo(cstr(missing.code) + " " + cstr(notText.code + wrong.code + 1))
|   return 0
