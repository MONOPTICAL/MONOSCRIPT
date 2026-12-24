// верно
use mono.json
[i32]main()
|   json.Value v = json.objectValue()
|   json.Value list = json.arrayValue()
|   list.add(json.intValue(1))
|   list.add(json.stringValue("two"))
|   v.put("a", list)
|   v.put("b", json.boolValue(true))
|   v.removeKey("a")
|   v.put("a", json.nullValue())
|   return len(json.stringify(v))
