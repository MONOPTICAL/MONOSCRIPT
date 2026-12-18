// expect-output: ok
// Тесты mono.core.bytes: ms test tests/frontend/lib/bytes_test.ms
use
|> mono.tests
|> mono.core.bytes

[bytes]of(string: s)
|   bytes b = bytes()
|   b.fromString(s)
|   return b

[bytes]zeros(i32: n)
|   bytes b = bytes()
|   b.init(n)
|   return b

[string]text(bytes: b)
|   return b.toString().value

// init и поля по умолчанию

[void]default_is_empty() @test
|   assert_eq(bytes().length(), 0)

[void]init_zeroes() @test
|   bytes b = zeros(1000)
|   assert_eq(b.length(), 1000)
|   for i in range(1000)
|   |   assert_eq(b.get(i).value->i32, 0)

[void]init_zero_length() @test
|   assert_eq(zeros(0).length(), 0)

[void]initNegative()
|   _ ^= zeros(-1)

[void]init_negative_panics() @test
|   assert_panics(initNegative)

// append меняет массив на месте: значение по умолчанию не должно быть общим
[void]fresh_instances_do_not_share_data() @test
|   bytes a = bytes()
|   bytes b = bytes()
|   a.append(1->u8)
|   a.append(of("xyz"))
|   assert_eq(b.length(), 0)
|   bytes c = bytes()
|   assert_eq(c.length(), 0)

// get и set

[result<void>]set_get_roundtrip() @test
|   bytes b = zeros(3)
|   b.set(0, 0->u8)?
|   b.set(1, 128->u8)?
|   b.set(2, 255->u8)?
|   assert_eq(b.get(0).value->i32, 0)
|   assert_eq(b.get(1).value->i32, 128)
|   assert_eq(b.get(2).value->i32, 255)
|   return ok()

[void]set_out_of_bounds_is_error() @test
|   bytes b = zeros(2)
|   assert_err(b.set(-1, 1->u8))
|   assert_err(b.set(2, 1->u8))
|   assert_err(bytes().set(0, 1->u8))

[void]get_out_of_bounds_is_error() @test
|   bytes b = zeros(2)
|   assert_err(b.get(-1))
|   assert_err(b.get(2))
|   assert_err(bytes().get(0))

// resize

[result<void>]resize_grow_keeps_data_and_zeroes_tail() @test
|   bytes b = of("ab")
|   b.resize(5)?
|   assert_eq(b.length(), 5)
|   assert_eq(b.get(0).value->i32, 97)
|   assert_eq(b.get(1).value->i32, 98)
|   for i in range(2, 5)
|   |   assert_eq(b.get(i).value->i32, 0)
|   return ok()

[result<void>]resize_shrink_truncates() @test
|   bytes b = of("hello")
|   b.resize(2)?
|   assert(text(b) == "he")
|   b.resize(0)?
|   assert_eq(b.length(), 0)
|   return ok()

[result<void>]resize_same_length() @test
|   bytes b = of("abc")
|   b.resize(3)?
|   assert(text(b) == "abc")
|   return ok()

[void]resize_negative_is_error() @test
|   bytes b = of("abc")
|   assert_err(b.resize(-1))
|   assert_eq(b.length(), 3)

// Ёмкость после push больше длины: resize до неё должен обнулить хвост, а не показать старое
[result<void>]resize_after_shrink_and_append_zeroes() @test
|   bytes b = of("abcdefgh")
|   b.resize(2)?
|   b.append(120->u8)
|   b.resize(6)?
|   assert_eq(b.get(2).value->i32, 120)
|   for i in range(3, 6)
|   |   assert_eq(b.get(i).value->i32, 0)
|   return ok()

// copy

[result<void>]copy_is_independent() @test
|   bytes a = of("abc")
|   bytes b = bytes()
|   b.copy(a)
|   assert(a == b)
|   b.set(0, 122->u8)?
|   b.append(100->u8)
|   assert(text(a) == "abc")
|   assert(text(b) == "zbcd")
|   return ok()

[void]copy_empty() @test
|   bytes b = of("abc")
|   b.copy(bytes())
|   assert_eq(b.length(), 0)

// append

[void]append_byte() @test
|   bytes b = bytes()
|   for i in range(300)
|   |   b.append((i % 256)->u8)
|   assert_eq(b.length(), 300)
|   assert_eq(b.get(255).value->i32, 255)
|   assert_eq(b.get(256).value->i32, 0)
|   assert_eq(b.get(299).value->i32, 43)

[void]append_array() @test
|   bytes b = of("ab")
|   array<u8> tail = [99->u8, 100->u8]
|   b.append(tail)
|   assert(text(b) == "abcd")
|   array<u8> empty = []
|   b.append(empty)
|   assert(text(b) == "abcd")

[void]append_bytes() @test
|   bytes b = of("GET ")
|   b.append(of("/index"))
|   b.append(bytes())
|   assert(text(b) == "GET /index")

[void]append_self_doubles() @test
|   bytes b = of("ab")
|   b.append(b)
|   assert(text(b) == "abab")
|   b.append(b)
|   assert(text(b) == "abababab")

[void]append_does_not_change_source() @test
|   bytes a = of("xy")
|   bytes b = of("12")
|   b.append(a)
|   a.append(122->u8)
|   assert(text(b) == "12xy")
|   assert(text(a) == "xyz")

[void]append_mixed_many() @test
|   bytes b = bytes()
|   array<u8> chunk = [1->u8, 2->u8, 3->u8]
|   for i in range(10000)
|   |   b.append(chunk)
|   |   b.append(9->u8)
|   assert_eq(b.length(), 40000)
|   assert_eq(b.get(39996).value->i32, 1)
|   assert_eq(b.get(39999).value->i32, 9)

// slice

[result<void>]slice_middle() @test
|   bytes b = of("hello world")
|   bytes w = b.slice(6, 11)?
|   assert(text(w) == "world")
|   bytes h = b.slice(0, 5)?
|   assert(text(h) == "hello")
|   bytes all = b.slice(0, 11)?
|   assert(text(all) == "hello world")
|   return ok()

[result<void>]slice_empty() @test
|   bytes b = of("abc")
|   bytes a = b.slice(1, 1)?
|   bytes c = b.slice(3, 3)?
|   bytes e = bytes().slice(0, 0)?
|   assert_eq(a.length(), 0)
|   assert_eq(c.length(), 0)
|   assert_eq(e.length(), 0)
|   return ok()

[void]slice_out_of_bounds_is_error() @test
|   bytes b = of("abc")
|   assert_err(b.slice(-1, 2))
|   assert_err(b.slice(0, 4))
|   assert_err(b.slice(2, 1))

[result<void>]slice_is_a_copy() @test
|   bytes b = of("abcdef")
|   bytes s = b.slice(1, 4)?
|   s.set(0, 88->u8)?
|   s.append(89->u8)
|   assert(text(b) == "abcdef")
|   assert(text(s) == "XcdY")
|   return ok()

// сравнение

[void]equality() @test
|   assert(of("abc") == of("abc"))
|   assert(!(of("abc") == of("abd")))
|   assert(of("abc") != of("abd"))
|   assert(of("abc") != of("ab"))
|   assert(of("ab") != of("abc"))
|   assert(bytes() == bytes())
|   assert(bytes() != of("a"))
|   assert(!(of("abc") != of("abc")))

[void]eq_method() @test
|   assert(of("x").eq(of("x")))
|   assert(!of("x").eq(of("y")))

[void]equality_with_zero_bytes() @test
|   bytes a = zeros(4)
|   bytes b = zeros(4)
|   assert(a == b)
|   _ ^= b.set(3, 1->u8)
|   assert(a != b)

[i1]sameInPure(bytes: a, bytes: b) @pure
|   return a == b and a.eq(b) and !(a != b) and a.indexOf(0->u8) == b.indexOf(0->u8)

[void]compare_inside_pure() @test
|   assert(sameInPure(of("q"), of("q")))

// indexOf

[void]index_of_byte() @test
|   bytes b = of("hello")
|   assert_eq(b.indexOf(104->u8), 0)
|   assert_eq(b.indexOf(108->u8), 2)
|   assert_eq(b.indexOf(111->u8), 4)
|   assert_eq(b.indexOf(122->u8), -1)
|   assert_eq(bytes().indexOf(0->u8), -1)

[result<void>]index_of_zero_and_high_byte() @test
|   bytes b = zeros(4)
|   b.set(2, 255->u8)?
|   assert_eq(b.indexOf(0->u8), 0)
|   assert_eq(b.indexOf(255->u8), 2)
|   return ok()

[void]index_of_bytes() @test
|   bytes b = of("GET / HTTP/1.1\r\nHost: x\r\n\r\nbody")
|   assert_eq(b.indexOf(of("GET")), 0)
|   assert_eq(b.indexOf(of("\r\n")), 14)
|   assert_eq(b.indexOf(of("\r\n\r\n")), 23)
|   assert_eq(b.indexOf(of("body")), 27)
|   assert_eq(b.indexOf(of("nope")), -1)

[void]index_of_bytes_edges() @test
|   bytes b = of("aaab")
|   assert_eq(b.indexOf(of("aab")), 1)
|   assert_eq(b.indexOf(of("aaab")), 0)
|   assert_eq(b.indexOf(of("aaabb")), -1)
|   assert_eq(b.indexOf(bytes()), 0)
|   assert_eq(bytes().indexOf(bytes()), 0)
|   assert_eq(bytes().indexOf(of("a")), -1)

// Совпадение после нулевого байта: поиск не должен останавливаться на нём как strstr
[result<void>]index_of_bytes_past_zero() @test
|   bytes b = zeros(3)
|   b.append(of("key"))
|   assert_eq(b.indexOf(of("key")), 3)
|   b.set(1, 107->u8)?
|   assert_eq(b.indexOf(of("key")), 3)
|   return ok()

// строки

[void]string_roundtrip() @test
|   assert(text(of("hello")) == "hello")
|   assert(text(of("")) == "")
|   assert_eq(of("").length(), 0)

[void]string_utf8_is_bytes() @test
|   bytes b = of("привет")
|   assert_eq(b.length(), 12)
|   assert_eq(b.get(0).value->i32, 208)
|   assert(text(b) == "привет")

[void]from_string_replaces_content() @test
|   bytes b = of("long content")
|   b.fromString("x")
|   assert(text(b) == "x")
|   assert_eq(b.length(), 1)

[void]to_string_with_zero_byte_is_error() @test
|   assert_err(zeros(1).toString())
|   bytes b = of("ab")
|   b.append(0->u8)
|   assert_err(b.toString())

[result<void>]to_string_is_a_copy() @test
|   bytes b = of("abc")
|   string s = b.toString()?
|   b.set(0, 120->u8)?
|   assert(s == "abc")
|   return ok()

// Как это будет в net: собрать запрос, найти конец заголовков, вырезать тело
[result<void>]http_like_framing() @test
|   bytes buf = bytes()
|   buf.append(of("POST /x HTTP/1.1\r\n"))
|   buf.append(of("Content-Length: 5\r\n\r\n"))
|   buf.append(of("hello"))
|   i32 end = buf.indexOf(of("\r\n\r\n"))
|   assert(end > 0)
|   bytes head = buf.slice(0, end)?
|   bytes body = buf.slice(end + 4, buf.length())?
|   assert(text(body) == "hello")
|   assert_eq(head.indexOf(of("Content-Length")), 18)
|   return ok()

// числа BE/LE

[string]hex(bytes: b)
|   string digits = "0123456789abcdef"
|   string out = ""
|   for i in range(b.length())
|   |   i32 v = b.get(i).value->i32
|   |   out = out + substr(digits, v / 16, 1) + substr(digits, v % 16, 1)
|   return out

[void]append_u16() @test
|   bytes b = bytes()
|   b.appendU16BE(4660->u16)
|   b.appendU16LE(4660->u16)
|   assert(hex(b) == "12343412")

[void]append_u32() @test
|   bytes b = bytes()
|   b.appendU32BE(305419896->u32)
|   b.appendU32LE(305419896->u32)
|   assert(hex(b) == "1234567878563412")

[void]append_u64() @test
|   bytes b = bytes()
|   u64 v = (305419896->u64 shl 32) bor 2596069104->u64
|   b.appendU64BE(v)
|   b.appendU64LE(v)
|   assert(hex(b) == "123456789abcdef0f0debc9a78563412")

[void]append_extremes() @test
|   bytes b = bytes()
|   b.appendU16BE(0->u16)
|   b.appendU16BE(65535->u16)
|   b.appendU32LE(bnot 0->u32)
|   b.appendU64BE(bnot 0->u64)
|   assert(hex(b) == "0000ffffffffffffffffffffffffffff")

[result<void>]read_u16() @test
|   bytes b = bytes()
|   b.appendU16BE(4660->u16)
|   assert_eq(b.readU16BE(0)?->i32, 4660)
|   assert_eq(b.readU16LE(0)?->i32, 13330)
|   return ok()

[result<void>]read_u32() @test
|   bytes b = bytes()
|   b.appendU32BE(305419896->u32)
|   assert(b.readU32BE(0)? == 305419896->u32)
|   assert(b.readU32LE(0)? == 2018915346->u32)
|   return ok()

[result<void>]roundtrip_all_widths() @test
|   u64 big = (4294967295->u64 shl 32) bor 1->u64
|   bytes b = bytes()
|   b.appendU16LE(65535->u16)
|   b.appendU32BE(4294967295->u32)
|   b.appendU64LE(big)
|   b.appendU64BE(big)
|   assert_eq(b.length(), 22)
|   assert_eq(b.readU16LE(0)?->i32, 65535)
|   assert(b.readU32BE(2)? == 4294967295->u32)
|   assert(b.readU64LE(6)? == big)
|   assert(b.readU64BE(14)? == big)
|   return ok()

// Знаковые значения: приведение из беззнакового сохраняет биты
[result<void>]signed_via_cast() @test
|   bytes b = bytes()
|   b.appendU16BE((-2)->u16)
|   b.appendU32LE((-100000)->u32)
|   assert(hex(b) == "fffe6079feff")
|   i16 small = b.readU16BE(0)?->i16
|   assert_eq(small->i32, -2)
|   assert_eq(b.readU32LE(2)?->i32, -100000)
|   return ok()

[result<void>]write_in_place() @test
|   bytes b = zeros(8)
|   b.writeU16BE(1, 43981->u16)?
|   b.writeU32LE(4, 16909060->u32)?
|   assert(hex(b) == "00abcd0004030201")
|   b.writeU64BE(0, 1->u64)?
|   assert(hex(b) == "0000000000000001")
|   assert_eq(b.length(), 8)
|   return ok()

[void]read_bounds() @test
|   bytes b = zeros(4)
|   assert_err(b.readU16BE(-1))
|   assert_err(b.readU16BE(3))
|   assert_err(b.readU32LE(1))
|   assert_err(b.readU64BE(0))
|   assert_err(bytes().readU16LE(0))
|   assert(b.readU16BE(2).ok)
|   assert(b.readU32BE(0).ok)

[void]write_bounds() @test
|   bytes b = zeros(4)
|   assert_err(b.writeU16BE(3, 1->u16))
|   assert_err(b.writeU32LE(-1, 1->u32))
|   assert_err(b.writeU64LE(0, 1->u64))
|   assert(hex(b) == "00000000")

// Большое смещение рядом с i32 max не должно переполнять проверку границ
[void]read_huge_offset() @test
|   bytes b = zeros(4)
|   assert_err(b.readU64BE(2147483647))
|   assert_err(b.writeU32BE(2147483646, 1->u32))

[void]append_uint_grows() @test
|   bytes b = bytes()
|   for i in range(10000)
|   |   b.appendU32BE(i->u32)
|   assert_eq(b.length(), 40000)
|   assert(b.readU32BE(4 * 9999).value == 9999->u32)
|   assert(b.readU32BE(4 * 256).value == 256->u32)

// Заголовок DNS-подобного пакета: собрать и разобрать в сетевом порядке
[result<void>]packet_header() @test
|   bytes p = bytes()
|   p.appendU16BE(48879->u16)
|   p.appendU16BE(256->u16)
|   p.appendU16BE(1->u16)
|   p.append(of("data"))
|   assert(hex(p) == "beef0100000164617461")
|   assert_eq(p.readU16BE(0)?->i32, 48879)
|   assert_eq(p.readU16BE(2)?->i32, 256)
|   assert_eq(p.readU16BE(4)?->i32, 1)
|   bytes rest = p.slice(6, p.length())?
|   assert(text(rest) == "data")
|   return ok()

[i32]main()
|   echo("ok")
|   return 0
