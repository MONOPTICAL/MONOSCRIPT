// expect-output: 3 -1 5 ok
// Чистая функция с unsafe: зовёт только @pure extern, пишет только в свои локальные массивы
[extern]c("c")
|   [usize]strlen(cstr: text) @pure
|   [ptr<char>]strchr(cstr: text, i32: ch) @pure
|   [ptr<void>]memset(ptr<void>: dst, i32: value, usize: n) @pure

[i32]size(string: text) @pure
|   unsafe
|   |   return c.strlen(text)->i32

[i32]find(string: text, char: ch) @pure
|   unsafe
|   |   ptr<char> hit = c.strchr(text, ch->i32)
|   |   if ptrNull(hit): return -1
|   |   return (hit - data(text))->i32

[i32]filled(i32: n) @pure
|   array<u8> bytes = make<u8>(n)
|   unsafe
|   |   c.memset(data(bytes), 1, n->usize)
|   i32 sum = 0
|   for b in bytes
|   |   sum += b->i32
|   return sum

[i32]main()
|   echo(cstr(size("abc")) + " " + cstr(find("abc", 'z')) + " " + cstr(filled(5)) + " ok")
|   return 0
