// expect-output: ok é€😀 9
// expect-output: 1 invalid UTF-8 at byte 1
// expect-output: 1 invalid UTF-8 at byte 0
// expect-output: 1 invalid UTF-8 at byte 0
// expect-output: 1 invalid UTF-8 at byte 0
// expect-output: 1 invalid UTF-8 at byte 0
// expect-output: 1 invalid UTF-8 at byte 2
// expect-output: 1 invalid UTF-8 at byte 0
// expect-output: 1 bytes contain a NUL byte
// expect-output: empty ok
use mono.core.bytes

[void]show(array<u8>: raw)
|   bytes b = bytes()
|   b.append(raw)
|   r ^= b.toString()
|   if r.ok: echo("ok " + r.value + " " + len(r.value))
|   else: echo(cstr(r.code) + " " + r.error)

[i32]main()
|   show([195, 169, 226, 130, 172, 240, 159, 152, 128])  // é € 😀: 2, 3 и 4 байта
|   show([97, 255])                // такого байта в UTF-8 нет
|   show([192, 175])               // "/" лишним байтом
|   show([224, 128, 175])          // "/" двумя лишними
|   show([237, 160, 128])          // суррогат U+D800
|   show([244, 144, 128, 128])     // больше U+10FFFF
|   show([97, 98, 226, 130])       // символ оборван
|   show([128])                    // продолжение без начала
|   show([97, 0])
|   bytes nothing = bytes()
|   if nothing.toString().ok: echo("empty ok")
|   return 0
