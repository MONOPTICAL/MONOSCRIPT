// Читает настройки сервера из файла. Что бы ни случилось с файлом, программа не падает
use
|> mono.json
|> mono.core.fs
|> mono.core.path

[struct]Config
|   string host = "localhost"
|   i64 port = 0

// result<T> это "значение или ошибка". Знак ? после вызова: если ошибка, сразу верни её наверх
[result<Config>]parseConfig(string: text)
|   json.Value root = json.parse(text)?
|   json.Value port = root.get("port")?
|   Config config = Config()
|   config.port = port.asInt()?
|   if config.port < 1 or config.port > 65535
|   |   return err(100, "port " + config.port + " is out of range")
|   // А тут ошибка не беда: нет host, берём запасное значение
|   json.Value host = root.get("host")? else json.stringValue("localhost")
|   config.host = host.asString()?
|   return ok(config)

[result<Config>]loadConfig(string: file)
|   string text = fs.readFile(file)?
|   return parseConfig(text)

[void]report(string: title, result<Config>: loaded)
|   if loaded.ok: echo(title + ": " + loaded.value.host + ":" + loaded.value.port)
|   else: echo(title + ": error " + loaded.code + ", " + loaded.error)

[result<void>]run(string: dir)
|   fs.mkdirAll(dir)?
|   string file = path.join(dir, "config.json")

|   report("no file", loadConfig(file))
|   fs.writeFile(file, "{\"port\": 80")?
|   report("broken json", loadConfig(file))
|   fs.writeFile(file, "{\"port\": 99999}")?
|   report("bad port", loadConfig(file))
|   fs.writeFile(file, "{\"port\": 8080, \"host\": \"example.org\"}")?
|   report("good", loadConfig(file))
|   return ok()

[i32]main()
|   string dir = "config_example_tmp"
|   attempt
|   |   run(dir)?
|   |   array<i32> ports = [80, 443]
|   |   i32 wanted = len(ports) + 5
|   |   echo("port " + ports[wanted])   // такого элемента нет, это паника
|   else error
|   |   echo("could not run: " + error.error)
|   panic info
|   |   echo("panic caught: " + info.message)
|   finally
|   |   // Выполнится всегда: и после ошибки, и после паники
|   |   _ ^= fs.removeAll(dir)
|   |   echo("temporary files removed")
|   return 0
