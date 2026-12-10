// Сборка дерева руками, put/add/removeKey, экранирование и pretty; разбор своего вывода даёт то же
// expect-output: {"id":7,"title":"say \"hi\"\\\t","score":null,"items":[true,1.5],"empty":[]}
// expect-output: true
// expect-output: {
// expect-output:     "id": 8,
// expect-output:     "items": [
// expect-output:         true,
// expect-output:         1.5
// expect-output:     ]
// expect-output: }
// expect-output: caught: json: add on object
use
|> mono.json

[i32]main()
|   json.Value root = json.objectValue()
|   root.put("id", json.intValue(7))
|   root.put("title", json.stringValue("say \"hi\"\\\t"))
|   root.put("score", json.floatValue(0.0 / 0.0))
|   json.Value items = json.arrayValue()
|   items.add(json.boolValue(true))
|   items.add(json.floatValue(1.5))
|   root.put("items", items)
|   root.put("empty", json.arrayValue())
|   string text = json.stringify(root)
|   echo(text)
|   json.Value again = json.parse(text)? else: echo(error.error); return 1
|   echo(cstr(json.stringify(again) == text))
|   root.put("id", json.intValue(8))
|   root.removeKey("title")
|   root.removeKey("score")
|   root.removeKey("empty")
|   root.removeKey("missing")
|   echo(json.pretty(root, 4))
|   attempt
|   |   root.add(json.nullValue())
|   panic info
|   |   echo("caught: " + info.message)
|   return 0
