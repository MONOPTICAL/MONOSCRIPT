// JSON через файл: pretty в файл, readFile и parse обратно
// expect-output: 8080 localhost
use
|> mono.json
|> mono.core.fs

[result<void>]run()
|   string path = "ms_test_json_file_roundtrip.json"
|   json.Value cfg = json.objectValue()
|   cfg.put("port", json.intValue(8080))
|   cfg.put("host", json.stringValue("localhost"))
|   fs.writeFile(path, json.pretty(cfg, 2))?
|   json.Value back = json.parse(fs.readFile(path)?)?
|   json.Value port = back.get("port")?
|   json.Value host = back.get("host")?
|   echo(cstr(port.asInt()?) + " " + host.asString()?)
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   return 0
