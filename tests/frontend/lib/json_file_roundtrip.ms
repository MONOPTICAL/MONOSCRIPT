// JSON через файл: pretty в файл, readFile и parse обратно
// expect-output: 8080 localhost
use
|> mono.json

[result<void>]run()
|   string path = "/tmp/ms_test_json_file_roundtrip.json"
|   json.Value cfg = json.objectValue()
|   cfg.put("port", json.intValue(8080))
|   cfg.put("host", json.stringValue("localhost"))
|   writeFile(path, json.pretty(cfg, 2))?
|   json.Value back = json.parse(readFile(path)?)?
|   json.Value port = back.get("port")?
|   json.Value host = back.get("host")?
|   echo(cstr(port.asInt()?) + " " + host.asString()?)
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   return 0
