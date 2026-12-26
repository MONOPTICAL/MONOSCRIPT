// expect-output: ok
// Кавычки, строки внутри полей, предел записи и место ошибки. Разрезы на куски проверяет tests/text_data.py
use
|> mono.tests
|> mono.csv
|> mono.text.utf8

[string]show(string: text)
|   array<array<string>> rows = csv.parse(text)? else: return error.error
|   string t = ""
|   for r in rows
|   |   t += "<"
|   |   for f in r
|   |   |   t += "[" + f + "]"
|   |   t += ">"
|   return t

[result<void>]limits()
|   csv.Reader r = csv.Reader()
|   r.maxRecord = 8
|   r.write("aa,bb\n\"long")
|   assert_eq(r.next()?, true)
|   assert_eq(r.record[1], "bb")
|   assert_eq(r.next()?, false)
|   r.write(" field\"\n")
|   assert_eq(r.next().code, 2)
|   assert_eq(r.line, 2)
|   assert_eq(r.next().code, 2)
|   csv.Reader many = csv.Reader()
|   many.maxRecord = 5
|   many.write(",,,,,,,,,")
|   assert_eq(many.next().code, 2)
|   return ok()

[i32]main()
|   assert_eq(show("a,b\r\n1,\"x,\"\"y\"\"\r\nz\"\n\n,\n\"\"\n"), "<[a][b]><[1][x,\"y\"\r\nz]><[][]><[]>")
|   assert_eq(show("a,b"), "<[a][b]>")
|   assert_eq(show("a,"), "<[a][]>")
|   assert_eq(show("a\rb"), "<[a]><[b]>")
|   assert_eq(show(""), "")
|   assert_eq(show(utf8.fromPoints([65279, 97])? else ""), "<[a]>")
|   assert_eq(show("a\"b"), "csv: line 1, column 2: a quote inside a field without quotes")
|   assert_eq(show("\"x\r\ny\"\n1,\"ab\"c"), "csv: line 3, column 7: text after the closing quote")
|   assert_eq(show("x\n1,\"ab\nc"), "csv: line 2, column 3: the quoted field is not closed")
|   array<array<string>> semi = csv.parseWith("1,5;2", ';')? else: return 1
|   assert_eq(semi[0][0], "1,5")
|   assert_eq(csv.line(["a", "b,c", "", "q\"", "n\n"]), "a,\"b,c\",,\"q\"\"\",\"n\n\"\n")
|   assert_eq(csv.line([""]), "\"\"\n")
|   assert_eq(csv.lineWith(["1,5", "2"], ';'), "1,5;2\n")
|   limits()? else: return 1
|   echo("ok")
|   return 0
