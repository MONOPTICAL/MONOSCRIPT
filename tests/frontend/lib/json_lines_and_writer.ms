// expect-output: ok
// JSON Lines кусками, пределы, номер строки в ошибке и запись документа по частям
use
|> mono.tests
|> mono.json
|> mono.core.strings

[void]feed(json.Lines: l, array<string>: seen)
|   while true
|   |   result<i1> r = l.next()
|   |   if !r.ok
|   |   |   push(seen, "" + r.code + " " + r.error)
|   |   |   continue
|   |   if !r.value: break
|   |   push(seen, "" + l.line + ": " + json.stringify(l.value))

[void]panics(string: message, func: f() -> void)
|   string caught = ""
|   attempt
|   |   f()
|   panic info
|   |   caught = info.message
|   assert_eq(caught, message)

[void]lines()
|   string text = "{\"a\":1}\n\n  \r\n[1,2]\r\n{bad}\n\"xxxxxxxxxxxxxxxxxxxxxxxxx\"\n[[[]]]\n7\n8"
|   array<string> want = ["1: {\"a\":1}", "4: [1,2]", "1 json: line 5, column 2: unexpected 'b', expected a string key", "4 json: line 6, column 21: the record is longer than 20 bytes", "json: line 7", "8: 7", "9: 8"]
|   for size in range(1, 12)
|   |   json.Lines l = json.Lines()
|   |   l.maxRecord = 20
|   |   l.maxDepth = 2
|   |   array<string> seen = []
|   |   i32 at = 0
|   |   while at < len(text)
|   |   |   i32 n = size
|   |   |   if n > len(text) - at: n = len(text) - at
|   |   |   l.write(substr(text, at, n))
|   |   |   feed(l, seen)
|   |   |   at += n
|   |   l.finish()
|   |   feed(l, seen)
|   |   assert_eq(len(seen), len(want))
|   |   for i in range(len(want))
|   |   |   if i == 4: assert(strings.indexOf(seen[i], want[i]) >= 0)
|   |   |   else: assert_eq(seen[i], want[i])

[result<void>]run()
|   lines()
|   array<json.Value> all = json.parseLines("1\n[2]\n")?
|   assert_eq(len(all), 2)
|   assert_eq(json.line(all[1]), "[2]\n")
|   assert_eq(json.parseLines("1\n2\n{\"a\":}").error, "json: line 3, column 6: unexpected '}', expected a value")
|
|   json.Writer w = json.Writer()
|   w.beginObject()
|   w.key("it\"ems")
|   w.beginArray()
|   string out = ""
|   for i in range(3)
|   |   w.value(json.intValue(i))
|   |   out += w.take()
|   w.beginObject()
|   w.end()
|   w.beginArray()
|   w.end()
|   w.end()
|   w.key("n")
|   w.value(json.nullValue())
|   assert_eq(w.isDone(), false)
|   w.end()
|   out += w.take()
|   assert_eq(w.isDone(), true)
|   assert_eq(out, "{\"it\\\"ems\":[0,1,2,{},[]],\"n\":null}")
|   assert_eq(json.stringify(json.parse(out)?), out)
|   panics("json.Writer: a value does not fit here: the document is complete or a key is missing", [void]() -> w.beginArray())
|   panics("json.Writer: nothing to end", [void]() -> w.end())
|   json.Writer small = json.Writer()
|   small.maxDepth = 1
|   small.beginArray()
|   panics("json.Writer: nesting is deeper than 1", [void]() -> small.beginArray())
|   panics("json.Writer: a key does not fit here", [void]() -> small.key("a"))
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
