// expect-output: ok
// Кодовые точки, границы, срезы и чтение по частям. Сверка с Python лежит в tests/text_data.py
use
|> mono.tests
|> mono.text.utf8
|> mono.text.unicode

[result<void>]run()
|   string text = "aé€😀"
|   assert_eq(len(text), 10)
|   assert_eq(utf8.count(text), 4)
|   array<i32> points = utf8.points(text)
|   assert_eq(points[0], 97)
|   assert_eq(points[3], 128512)
|   assert_eq(utf8.fromPoints(points)?, text)
|   assert_eq(utf8.encode(0).ok, false)
|   assert_eq(utf8.encode(55296).ok, false)
|   assert_eq(utf8.encode(1114112).ok, false)
|   i32 i = 0
|   i32 steps = 0
|   while i < len(text)
|   |   assert_eq(utf8.at(text, i), points[steps])
|   |   assert_eq(utf8.previous(text, utf8.next(text, i)), i)
|   |   i = utf8.next(text, i)
|   |   steps += 1
|   assert_eq(steps, 4)
|
|   assert_eq(utf8.isBoundary(text, 2), false)
|   assert_eq(utf8.floor(text, 2), 1)
|   assert_eq(utf8.ceil(text, 2), 3)
|   assert_eq(utf8.slice(text, 1, 3)?, "é")
|   assert_eq(utf8.slice(text, 1, 2).ok, false)
|   assert_eq(utf8.slice(text, 1, 11).ok, false)
|   assert_eq(utf8.truncate(text, 5), "aé")
|   assert_eq(utf8.truncate(text, 100), text)
|   assert_eq(utf8.substr(text, 1, 2), "é€")
|   assert_eq(utf8.offset(text, 2), 3)
|   assert_eq(utf8.offset(text, 9), 10)
|
|   array<u8> broken = [97, 255, 98]
|   assert_eq(utf8.fromBytes(broken).ok, false)
|   assert_eq(utf8.isValid(text), true)
|   assert_eq(utf8.errorAt(text), -1)
|   utf8.Decoder d = utf8.Decoder()
|   array<u8> bytes = utf8.toBytes("€")
|   array<u8> first = [bytes[0], bytes[1]]
|   array<u8> second = [bytes[2]]
|   assert_eq(d.write(first)?, "")
|   assert_eq(d.write(second)?, "€")
|   assert_eq(d.write(first)?, "")
|   assert_eq(d.finish().ok, false)
|   utf8.Decoder soft = utf8.Decoder()
|   soft.lossy = true
|   assert_eq(soft.write(broken)?, "a�b")
|
|   assert_eq(unicode.version(), "18.0.0")
|   assert_eq(unicode.upper("привет, é"), "ПРИВЕТ, É")
|   assert_eq(unicode.lower("ΑΒΓ"), "αβγ")
|   assert_eq(unicode.nfd("é") == "é", false)
|   assert_eq(unicode.nfc(unicode.nfd("é")), "é")
|   assert_eq(unicode.nfkc("ﬁ²"), "fi2")
|   assert_eq(unicode.same("Straße", "STRASSE"), true)
|   assert_eq(unicode.same("é", unicode.nfd("É")), true)
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
