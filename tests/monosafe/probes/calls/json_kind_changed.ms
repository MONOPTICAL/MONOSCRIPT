// ошибка
use mono.json
[i32]main()
|   json.Value v = json.objectValue()
|   v.kind = json.Kind.Int
|   v.put("a", json.intValue(1))
|   return 0
