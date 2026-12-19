// expect-output: ok
// mono.core.time: форматы и то, что локальное время и UTC разбираются в свой буфер
use
|> mono.tests
|> mono.core.time

[i32]main()
|   string now = time.current()? else ""
|   string day = time.date()? else ""
|   string utc = time.utc()? else ""
|   assert_eq(len(now), 19)
|   assert_eq(len(day), 10)
|   assert_eq(len(utc), 19)
|   assert_eq(now[4], '-')
|   assert_eq(now[13], ':')
|   assert_eq(strings_prefix(now, day), true)
|   echo("ok")
|   return 0

[i1]strings_prefix(string: text, string: prefix) @pure
|   if len(prefix) > len(text): return false
|   for i in range(0, len(prefix))
|   |   if text[i] != prefix[i]: return false
|   return true
