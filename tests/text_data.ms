// Works on files in the current directory, tests/text_data.py prepares them and checks the results against Python
use
|> mono.core.fs
|> mono.text.utf8
|> mono.text.unicode
|> mono.encoding
|> mono.csv
|> mono.json

[array<u8>]cut(array<u8>: data, i32: start, i32: size)
|   array<u8> part = []
|   for i in range(start, min(start + size, len(data)))
|   |   push(part, data[i])
|   return part

[i32]min(i32: a, i32: b)
|   if a < b: return a
|   return b

[result<void>]unicodeMaps()
|   string all = fs.readFile("points.txt")?
|   fs.writeFile("lower", unicode.lower(all))?
|   fs.writeFile("upper", unicode.upper(all))?
|   fs.writeFile("fold", unicode.fold(all))?
|   fs.writeFile("nfc", unicode.nfc(all))?
|   fs.writeFile("nfd", unicode.nfd(all))?
|   fs.writeFile("nfkc", unicode.nfkc(all))?
|   fs.writeFile("nfkd", unicode.nfkd(all))?
|   return ok()

// One line per input: whether it is UTF-8. Whatever the size of the parts, Decoder has to agree with fromBytes
[result<void>]decoding()
|   string report = ""
|   array<string> lines = split(fs.readFile("bytes.txt")?, "\n")
|   for text in lines
|   |   array<u8> data = encoding.fromHex(text)?
|   |   result<string> whole = utf8.fromBytes(data)
|   |   for size in range(1, 6)
|   |   |   utf8.Decoder d = utf8.Decoder()
|   |   |   string joined = ""
|   |   |   i1 good = true
|   |   |   for k in range(len(data) / size + 1)
|   |   |   |   result<string> part = d.write(cut(data, k * size, size))
|   |   |   |   if part.ok: joined += part.value
|   |   |   |   else: good = false
|   |   |   result<string> last = d.finish()
|   |   |   if !last.ok: good = false
|   |   |   if good != whole.ok: return err("decoder disagrees on " + text)
|   |   |   if good and joined != whole.value: return err("decoder lost text in " + text)
|   |   if whole.ok: report += "1"
|   |   else: report += "0"
|   fs.writeFile("decoded", report)?
|   return ok()

[result<void>]base()
|   string out = ""
|   array<string> lines = split(fs.readFile("bytes.txt")?, "\n")
|   for text in lines
|   |   array<u8> data = encoding.fromHex(text)?
|   |   string b = encoding.toBase64(data)
|   |   string u = encoding.toBase64Url(data)
|   |   out += b + " " + u + "\n"
|   |   array<u8> back = encoding.fromBase64(b)?
|   |   array<u8> backUrl = encoding.fromBase64Url(u)?
|   |   if encoding.toHex(back) != text or encoding.toHex(backUrl) != text: return err("base64 round trip " + text)
|   fs.writeFile("base", out)?
|   return ok()

[json.Value]table(array<array<string>>: records)
|   json.Value rows = json.arrayValue()
|   for fields in records
|   |   json.Value row = json.arrayValue()
|   |   for f in fields
|   |   |   row.add(json.stringValue(f))
|   |   rows.add(row)
|   return rows

[result<void>]tables()
|   string text = fs.readFile("table.csv")?
|   array<array<string>> records = csv.parse(text)?
|   string whole = json.stringify(table(records))
|   array<i32> sizes = [1, 2, 3, 7, 1000]
|   for size in sizes
|   |   csv.Reader r = csv.Reader()
|   |   array<array<string>> found = []
|   |   i32 at = 0
|   |   while at < len(text)
|   |   |   i32 n = min(size, len(text) - at)
|   |   |   r.write(substr(text, at, n))
|   |   |   at += n
|   |   |   while r.next()?
|   |   |   |   push(found, r.record)
|   |   r.finish()
|   |   while r.next()?
|   |   |   push(found, r.record)
|   |   if json.stringify(table(found)) != whole: return err("csv parts of " + size)
|   fs.writeFile("table.json", whole)?
|   fs.writeFile("again.csv", csv.format(records))?
|   return ok()

[result<void>]run()
|   unicodeMaps()?
|   decoding()?
|   base()?
|   tables()?
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("Unicode " + unicode.version())
|   return 0
