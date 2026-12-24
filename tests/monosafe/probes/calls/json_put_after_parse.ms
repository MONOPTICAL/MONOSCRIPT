// ошибка
use mono.json
[i32]main()
|   json.Value v = json.parse("[1]")? else json.objectValue()
|   v.put("a", json.intValue(1))
|   return 0
