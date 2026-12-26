// expect-output: 3 json: key 'b' has no value
// expect-output: {"a":1,"b":null,"c":3}
// expect-output: {"a":1,"b":null,"c":3}
// expect-output: {"a":1,"b":null,"c":3,"d":5}
// expect-output: {"b":null,"c":3,"d":5}
// keys и items открыты: руками их можно сделать разной длины, и паниковать json на этом не должен
use mono.json

[i32]main()
|   json.Value v = json.objectValue()
|   v.put("a", json.intValue(1))
|   v.put("b", json.intValue(2))
|   pop(v.items)
|   result<json.Value> b = v.get("b")
|   if !b.ok: echo(cstr(b.code) + " " + b.error)
|   v.put("c", json.intValue(3))
|   echo(json.stringify(v))
|   push(v.items, json.intValue(4))
|   echo(json.stringify(v))
|   v.put("d", json.intValue(5))
|   echo(json.stringify(v))
|   push(v.items, json.intValue(6))
|   v.removeKey("a")
|   echo(json.stringify(v))
|   return 0
