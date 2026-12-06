// Ошибки разбора: код и место в тексте
// expect-output: 1 json: line 1, column 1: unexpected end of input, expected a value
// expect-output: 1 json: line 1, column 5: unexpected ']', expected a value
// expect-output: 1 json: line 2, column 3: unexpected ',', expected a string key
// expect-output: 1 json: line 1, column 3: leading zeros are not allowed
// expect-output: 1 json: line 1, column 1: string is not closed
// expect-output: 1 json: line 1, column 4: control character 10 inside a string, write it as an escape
// expect-output: 1 json: line 1, column 2: lone low surrogate \udc00
// expect-output: 1 json: line 1, column 2: \u0000 is not supported: strings cannot hold a NUL byte
// expect-output: 1 json: line 1, column 4: unexpected 'x' after the value
// expect-output: 3 json: line 1, column 2: number 1e400 is out of range
// expect-output: 1 json: line 1, column 1: unexpected 't', expected true
// expect-output: 1 json: line 1, column 2: unknown escape \q
// expect-output: 1 json: line 1, column 6: unexpected end of input, expected ',' or ']'
use
|> mono.json

[void]show(string: source)
|   result<json.Value> r = json.parse(source)
|   if r.ok: echo("parsed")
|   else: echo(cstr(r.code) + " " + r.error)

[i32]main()
|   show("")
|   show("[1, ]")
|   show("{\"a\": 1,\n  ,}")
|   show("[01]")
|   show("\"abc")
|   show("\"ab\ncd\"")
|   show("\"\\udc00\"")
|   show("\"\\u0000\"")
|   show("{} x")
|   show("[1e400]")
|   show("tru")
|   show("\"\\q\"")
|   show("[1, 2")
|   return 0
