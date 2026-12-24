// Проверка поля действует, пока его никто не мог поменять
use mono.json
[struct]Cursor
|   string text = ""
|   i32 at = 0
|   i32 seen = 0

[i32]current(Cursor: r)
|   if r.at < 0 or r.at >= len(r.text): return -1
|   r.seen += 1                 // другое поле, проверку at это не портит
|   return r.text[r.at]->i32

[i32]spaces(Cursor: r)
|   i32 found = 0
|   while r.at >= 0 and r.at < len(r.text)
|   |   if r.text[r.at] == ' ': found += 1
|   |   r.at += 1
|   return found

[i32]main()
|   Cursor r = Cursor()
|   r.text = "a b c"
|   echo(cstr(current(r)) + " " + spaces(r) + " " + json.stringify(json.parse("[1, {\"a\": 2}]")? else json.nullValue()))
|   return 0
