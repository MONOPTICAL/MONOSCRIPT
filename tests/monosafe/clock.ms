// Часы, сон и RFC 3339 доказываются целиком: вызовы ОС спрятаны в D, а не в extern
use mono.core.time

[result<string>]later(string: text) @effects()
|   time.Timestamp t = time.parseRfc3339(text)?
|   return t.withOffset(60).rfc3339(3)

[i32]main()
|   time.Instant start = time.monotonic()
|   time.sleepMillis(1)
|   time.Duration spent = start.elapsed() + time.hours(2)
|   echo(cstr(spent.millis() > 0) + " " + (later("2026-12-26T10:00:00Z")? else "?") + " " + (time.now().rfc3339()? else "?"))
|   return 0
