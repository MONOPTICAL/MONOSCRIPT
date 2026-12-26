// expect-output: rfc3339 ok
// Unix-время посчитано в Python, а не этим же кодом
use mono.core.time, mono.tests

[void]same(i64: unix, string: text)
|   time.Timestamp t = time.parseRfc3339(text).value
|   assert(t.seconds == unix and t.nanos == 0, text + ": " + t.seconds)
|   assert_eq(t.rfc3339().value, text)

[void]shown(string: text, string: want)
|   assert_eq(time.parseRfc3339(text).value.rfc3339().value, want)

[void]rejected(string: text, i32: code)
|   result<time.Timestamp> r = time.parseRfc3339(text)
|   if r.ok: fail("accepted " + text)
|   assert(r.code == code, text + ": code " + r.code + ", " + r.error)

[string]utc(i64: seconds) @pure
|   return time.fromUnix(seconds).rfc3339()? else "error"

[i32]main()
|   same(0, "1970-01-01T00:00:00Z")
|   same(-1, "1969-12-31T23:59:59Z")
|   same(951825600, "2000-02-29T12:00:00Z")
|   same(-2203891200, "1900-03-01T00:00:00Z")
|   same(1709229600, "2024-02-29T23:30:00+05:30")
|   same(1704110399, "2023-12-31T23:59:59-12:00")
|   same(-62135596800, "0001-01-01T00:00:00Z")
|   same(253402300799, "9999-12-31T23:59:59Z")
|   same(1767139260, "2026-01-01T00:00:00+23:59")
|   same(1767311940, "2026-01-01T00:00:00-23:59")
|   same(4107542399, "2100-02-28T23:59:59Z")
|   same(13600998000, "2400-12-31T00:00:00+01:00")
|   array<string> syntax = ["", "2026-12-26", "2026-12-26T10:00:00", "2026-12-26 10:00:00Z", "2026-12-26T10:00Z", "2026-12-26T10:00:00.Z", "2026-12-26T10:00:00,5Z", "2026-12-26T10:00:00+0300", "2026-12-26T10:00:00+03", "2026-12-26T10:00:00Zx", "2026-12-26T10:00:00Z ", " 2026-12-26T10:00:00Z", "26-12-26T10:00:00Z", "2026-1-26T10:00:00Z", "+026-12-26T10:00:00Z", "2026/12/26T10:00:00Z", "2026-12-26T10:00:00 03:00", "2026-12-26T1a:00:00Z"]
|   for text in syntax
|   |   rejected(text, 1)
|   array<string> range = ["2026-00-10T10:00:00Z", "2026-13-10T10:00:00Z", "2026-12-00T10:00:00Z", "2026-12-32T10:00:00Z", "2026-04-31T10:00:00Z", "2026-02-29T10:00:00Z", "2100-02-29T10:00:00Z", "2026-12-26T24:00:00Z", "2026-12-26T10:60:00Z", "2016-12-31T23:59:60Z", "2026-12-26T10:00:00+24:00", "2026-12-26T10:00:00+03:60"]
|   for text in range
|   |   rejected(text, 2)
|   // Строчные t и z, -00:00, доли длиннее девяти цифр отбрасываются
|   shown("2026-12-26t10:00:00z", "2026-12-26T10:00:00Z")
|   shown("2026-12-26T10:00:00-00:00", "2026-12-26T10:00:00Z")
|   shown("2026-12-26T10:00:00.5Z", "2026-12-26T10:00:00.500Z")
|   shown("2026-12-26T10:00:00.000001Z", "2026-12-26T10:00:00.000001Z")
|   shown("2026-12-26T10:00:00.1234567899999Z", "2026-12-26T10:00:00.123456789Z")
|   shown("2026-12-26T10:00:00.000Z", "2026-12-26T10:00:00Z")
|   shown("0000-01-01T00:00:00Z", "0000-01-01T00:00:00Z")
|   shown("0000-02-29T00:00:00+01:00", "0000-02-29T00:00:00+01:00")
|   shown("0000-12-31T00:00:00Z", "0000-12-31T00:00:00Z")
|   time.Timestamp t = time.parseRfc3339("2026-12-31T23:59:59.999999999Z").value
|   assert_eq(t.rfc3339(0).value, "2026-12-31T23:59:59Z")
|   assert_eq(t.rfc3339(3).value, "2026-12-31T23:59:59.999Z")
|   assert_eq(t.withOffset(-90).rfc3339(1).value, "2026-12-31T22:29:59.9-01:30")
|   assert(t.withOffset(180).seconds == t.seconds, "the same moment")
|   // Целые миллисекунды, в том числе до 1970 года
|   assert_eq(time.fromUnixMillis(-1).rfc3339().value, "1969-12-31T23:59:59.999Z")
|   assert(time.fromUnixMillis(-1).unixMillis() == -1 and time.fromUnixMillis(1234567).unixMillis() == 1234567, "unixMillis")
|   assert(time.fromUnixMillis(-9223372036854775807 - 1).unixMillis() == -9223372036854775807 - 1, "smallest unixMillis")
|   // Годы вне 0000..9999 записать нельзя
|   assert_eq(utc(-62167219200), "0000-01-01T00:00:00Z")
|   assert_eq(utc(-62167219201), "error")
|   assert_eq(utc(253402300800), "error")
|   assert_eq(utc(9223372036854775807), "error")
|   assert_eq(utc(-9223372036854775807), "error")
|   assert_err(time.fromUnix(253402300799).withOffset(1).rfc3339())
|   assert_panics([void]() -> echo(cstr(time.fromUnix(0).withOffset(1440).seconds)))
|   assert_panics([void]() -> echo(time.fromUnix(0).rfc3339(10).value))
|   echo("rfc3339 ok")
|   return 0
