// json.parse: все виды значений, UTF-8 и суррогатные пары, большие числа, повтор ключа
// expect-output: {"name":"Ann","age":31,"tags":["a","b\né😀"],"x":2500.0,"ok":true,"none":null,"big":1.2345678901234567e+19,"neg":-9223372036854775808}
// expect-output: Ann 31 8 object
// expect-output: 2 true
// expect-output: [] {} "" 0 -0.0 0.5
// expect-output: 2500 true
use
|> mono.json

[i32]main()
|   string src = "{\"name\": \"Ann\", \"age\": 31, \"tags\": [\"a\", \"b\\n\\u00e9\\ud83d\\ude00\"], \"x\": 2.5e3, \"ok\": true, \"none\": null, \"big\": 12345678901234567890, \"neg\": -9223372036854775808}"
|   json.Value v = json.parse(src)? else: echo(error.error); return 1
|   echo(json.stringify(v))
|   json.Value name = v.get("name")? else json.nullValue()
|   json.Value age = v.get("age")? else json.nullValue()
|   echo((name.asString()? else "?") + " " + cstr(age.asInt()? else -1) + " " + cstr(v.len()) + " " + v.typeName())
|   json.Value dup = json.parse(" {\"a\": 1, \"a\": 2}\n")? else: echo(error.error); return 1
|   json.Value a = dup.get("a")? else json.nullValue()
|   echo(cstr(a.integer) + " " + cstr(dup.len() == 1))
|   json.Value small = json.parse("[[], {}, \"\", 0, -0.0, 5e-1]")? else: echo(error.error); return 1
|   string out = ""
|   for item in small.items
|   |   if len(out) > 0: out = out + " "
|   |   out = out + json.stringify(item)
|   echo(out)
|   json.Value x = v.get("x")? else json.nullValue()
|   echo(cstr(x.asInt()? else -1) + " " + cstr(x.kind == json.Kind.Float))
|   return 0
