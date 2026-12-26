// expect-output: time=1970-01-01T00:00:01.500Z level=WARN msg="disk is almost full" path=/var free=5 empty=""
// expect-output: time=1970-01-01T00:00:00.000Z level=INFO msg="a\nlevel=ERROR msg=b\u001b[2J" "k 1"="a=b" quote="\"" path="C:\\x" text=привет
// expect-output: log ok
use mono.log, mono.core.time, mono.tests

// Журнал не отдаёт unknown, в stdout не пишет, окружение и аргументы не читает
[void]serve(log.Logger: logger) @effects(io.stderr, time.read, state.mutate)
|   log.Logger request = logger.with({"id": "7", "user": "ann"})
|   request.info("start")
|   request.warn("slow", {"ms": "900", "user": "bob"})
|   logger.error("failed")

[string]shown(log.Record: r)
|   string line = log.levelName(r.level) + " " + r.message
|   for key in r.fields
|   |   line += " " + key + "=" + r.fields[key]
|   return line

[i32]main()
|   log.Record r = log.Record()
|   r.at = time.fromUnixMillis(1500)
|   r.level = log.Level.Warn
|   r.message = "disk is almost full"
|   r.fields = {"path": "/var", "free": "5", "empty": ""}
|   echo(log.format(r))
|   // Чужой текст не может начать новую запись и подделать поля
|   log.Record odd = log.Record()
|   odd.message = "a\nlevel=ERROR msg=b" + cstr(27->char) + "[2J"
|   odd.fields = {"k 1": "a=b", "quote": "\"", "path": "C:\\x", "text": "привет"}
|   echo(log.format(odd))
|
|   log.Logger seen = log.capture()
|   i64 before = time.now().seconds
|   serve(seen)
|   assert_eq(len(seen.records), 3)
|   assert_eq(shown(seen.records[0]), "INFO start id=7 user=ann")
|   assert_eq(shown(seen.records[1]), "WARN slow id=7 user=bob ms=900")
|   assert_eq(shown(seen.records[2]), "ERROR failed")
|   assert(seen.records[0].at.seconds >= before and seen.records[0].at.offset == 0, "time of a record")
|
|   seen.debug("kept", {"n": "1"})
|   assert_eq(len(seen.records), 4)
|   seen.level = log.Level.Error
|   seen.debug("dropped")
|   seen.info("dropped")
|   seen.warn("dropped")
|   seen.error("kept", {"n": "2"})
|   assert_eq(len(seen.records), 5)
|   assert(!seen.enabled(log.Level.Warn) and seen.enabled(log.Level.Error), "enabled")
|
|   // Поля копируются: изменить запись задним числом нельзя
|   log.Logger other = log.capture()
|   map<string, string> fields = {"a": "1"}
|   other.info("copy", fields)
|   fields["a"] = "2"
|   assert_eq(other.records[0].fields["a"], "1")
|
|   log.Logger real = log.create()
|   assert(!real.enabled(log.Level.Debug) and real.enabled(log.Level.Info), "Info by default")
|   assert(log.create(log.Level.Debug).enabled(log.Level.Debug), "level of create")
|   real.debug("must not be printed")
|   assert_eq(len(real.records), 0)
|   echo("log ok")
|   return 0
