// expect-output: duration ok
use mono.core.time, mono.tests

[time.Duration]total() @pure
|   return time.hours(1) + time.minutes(2) - time.seconds(3) + time.millis(4) + time.micros(5) + time.nanos(6)

[time.Duration]pause(i64: milliseconds) @effects(time.read)
|   time.Instant start = time.monotonic()
|   time.sleepMillis(milliseconds)
|   return start.elapsed()

[i64]sum(i64: a, i64: b) @pure
|   time.Duration d = time.nanos(a) + time.nanos(b)
|   return d.nanos

[i64]difference(i64: a, i64: b) @pure
|   time.Duration d = time.nanos(a) - time.nanos(b)
|   return d.nanos

[i32]main()
|   i64 top = 9223372036854775807
|   i64 low = -9223372036854775807 - 1
|   assert(total().nanos == 3717004005006, cstr(total().nanos))
|   assert(time.millis(1500).seconds() == 1.5 and time.micros(-1999).millis() == -1, "units")
|   assert(time.millis(1) < time.seconds(1) and time.seconds(1) > time.millis(999) and time.seconds(60) == time.minutes(1), "comparison")
|   // Не заворачивается, а останавливается на границе
|   assert(time.hours(top).nanos == top and time.hours(low).nanos == low, "limits of units")
|   assert(time.micros(9223372036854775).nanos == 9223372036854775000 and time.micros(9223372036854776).nanos == top, "edge of units")
|   assert(sum(top, 1) == top and difference(low, 1) == low, "limits of sums")
|   assert(difference(0, low) == top and difference(-1, low) == top, "minus the minimum")
|   // Сон не короче заданного, ноль и отрицательное возвращаются сразу
|   assert(pause(30).millis() >= 30, "sleep")
|   assert(pause(0).millis() < 1000 and pause(-5).millis() < 1000 and pause(low).millis() < 1000, "no sleep")
|   time.Instant a = time.monotonic()
|   time.sleepFor(time.micros(1500))
|   time.Instant b = time.monotonic()
|   assert(b.since(a).nanos >= 1500000 and a.since(b).nanos < 0, "since")
|   // now() и старая utc() показывают одно время: совпадает хотя бы одна из попыток, если секунда сменилась посередине
|   i1 same = false
|   for i in range(3)
|   |   string old = time.utc().value
|   |   string fresh = time.now().rfc3339(0).value
|   |   if substr(old, 0, 10) == substr(fresh, 0, 10) and substr(old, 11, 8) == substr(fresh, 11, 8): same = true
|   assert(same, "now() differs from utc()")
|   echo("duration ok")
|   return 0
