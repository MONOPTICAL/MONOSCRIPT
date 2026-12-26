// expect-output: integers ok
// Границы каждого целого типа во всех основаниях 2..36. Строки 64-битных границ посчитаны отдельно, не через fmt
use mono.core.parse, mono.core.strings, mono.fmt, mono.tests

// основание, max u64, max u64 + 1, max i64, max i64 + 1, min i64, min i64 - 1
const string EDGES =
|   \\2 1111111111111111111111111111111111111111111111111111111111111111 10000000000000000000000000000000000000000000000000000000000000000 111111111111111111111111111111111111111111111111111111111111111 1000000000000000000000000000000000000000000000000000000000000000 -1000000000000000000000000000000000000000000000000000000000000000 -1000000000000000000000000000000000000000000000000000000000000001
|   \\3 11112220022122120101211020120210210211220 11112220022122120101211020120210210211221 2021110011022210012102010021220101220221 2021110011022210012102010021220101220222 -2021110011022210012102010021220101220222 -2021110011022210012102010021220101221000
|   \\4 33333333333333333333333333333333 100000000000000000000000000000000 13333333333333333333333333333333 20000000000000000000000000000000 -20000000000000000000000000000000 -20000000000000000000000000000001
|   \\5 2214220303114400424121122430 2214220303114400424121122431 1104332401304422434310311212 1104332401304422434310311213 -1104332401304422434310311213 -1104332401304422434310311214
|   \\6 3520522010102100444244423 3520522010102100444244424 1540241003031030222122211 1540241003031030222122212 -1540241003031030222122212 -1540241003031030222122213
|   \\7 45012021522523134134601 45012021522523134134602 22341010611245052052300 22341010611245052052301 -22341010611245052052301 -22341010611245052052302
|   \\8 1777777777777777777777 2000000000000000000000 777777777777777777777 1000000000000000000000 -1000000000000000000000 -1000000000000000000001
|   \\9 145808576354216723756 145808576354216723757 67404283172107811827 67404283172107811828 -67404283172107811828 -67404283172107811830
|   \\10 18446744073709551615 18446744073709551616 9223372036854775807 9223372036854775808 -9223372036854775808 -9223372036854775809
|   \\11 335500516a429071284 335500516a429071285 1728002635214590697 1728002635214590698 -1728002635214590698 -1728002635214590699
|   \\12 839365134a2a240713 839365134a2a240714 41a792678515120367 41a792678515120368 -41a792678515120368 -41a792678515120369
|   \\13 219505a9511a867b72 219505a9511a867b73 10b269549075433c37 10b269549075433c38 -10b269549075433c38 -10b269549075433c39
|   \\14 8681049adb03db171 8681049adb03db172 4340724c6c71dc7a7 4340724c6c71dc7a8 -4340724c6c71dc7a8 -4340724c6c71dc7a9
|   \\15 2c1d56b648c6cd110 2c1d56b648c6cd111 160e2ad3246366807 160e2ad3246366808 -160e2ad3246366808 -160e2ad3246366809
|   \\16 ffffffffffffffff 10000000000000000 7fffffffffffffff 8000000000000000 -8000000000000000 -8000000000000001
|   \\17 67979g60f5428010 67979g60f5428011 33d3d8307b214008 33d3d8307b214009 -33d3d8307b214009 -33d3d8307b21400a
|   \\18 2d3fgb0b9cg4bd2f 2d3fgb0b9cg4bd2g 16agh595df825fa7 16agh595df825fa8 -16agh595df825fa8 -16agh595df825fa9
|   \\19 141c8786h1ccaagg 141c8786h1ccaagh ba643dci0ffeehh ba643dci0ffeehi -ba643dci0ffeehi -ba643dci0ffeei0
|   \\20 b53bjh07be4dj0f b53bjh07be4dj0g 5cbfjia3fh26ja7 5cbfjia3fh26ja8 -5cbfjia3fh26ja8 -5cbfjia3fh26ja9
|   \\21 5e8g4ggg7g56dif 5e8g4ggg7g56dig 2heiciiie82dh97 2heiciiie82dh98 -2heiciiie82dh98 -2heiciiie82dh99
|   \\22 2l4lf104353j8kf 2l4lf104353j8kg 1adaibb21dckfa7 1adaibb21dckfa8 -1adaibb21dckfa8 -1adaibb21dckfa9
|   \\23 1ddh88h2782i515 1ddh88h2782i516 i6k448cf4192c2 i6k448cf4192c3 -i6k448cf4192c3 -i6k448cf4192c4
|   \\24 l12ee5fn0ji1if l12ee5fn0ji1ig acd772jnc9l0l7 acd772jnc9l0l8 -acd772jnc9l0l8 -acd772jnc9l0l9
|   \\25 c9c336o0mlb7ef c9c336o0mlb7eg 64ie1focnn5g77 64ie1focnn5g78 -64ie1focnn5g78 -64ie1focnn5g79
|   \\26 7b7n2pcniokcgf 7b7n2pcniokcgg 3igoecjbmca687 3igoecjbmca688 -3igoecjbmca688 -3igoecjbmca689
|   \\27 4eo8hfam6fllmo 4eo8hfam6fllmp 27c48l5b37oaop 27c48l5b37oaoq -27c48l5b37oaoq -27c48l5b37oap0
|   \\28 2nc6j26l66rhof 2nc6j26l66rhog 1bk39f3ah3dmq7 1bk39f3ah3dmq8 -1bk39f3ah3dmq8 -1bk39f3ah3dmq9
|   \\29 1n3rsh11f098rn 1n3rsh11f098ro q1se8f0m04isb q1se8f0m04isc -q1se8f0m04isc -q1se8f0m04isd
|   \\30 14l9lkmo30o40f 14l9lkmo30o40g hajppbc1fc207 hajppbc1fc208 -hajppbc1fc208 -hajppbc1fc209
|   \\31 nd075ib45k86f nd075ib45k86g bm03i95hia437 bm03i95hia438 -bm03i95hia438 -bm03i95hia439
|   \\32 fvvvvvvvvvvvv g000000000000 7vvvvvvvvvvvv 8000000000000 -8000000000000 -8000000000001
|   \\33 b1w8p7j5q9r6f b1w8p7j5q9r6g 5hg4ck9jd4u37 5hg4ck9jd4u38 -5hg4ck9jd4u38 -5hg4ck9jd4u39
|   \\34 7orp63sh4dphh 7orp63sh4dphi 3tdtk1v8j6tpp 3tdtk1v8j6tpq -3tdtk1v8j6tpq -3tdtk1v8j6tpr
|   \\35 5g24a25twkwff 5g24a25twkwfg 2pijmikexrxp7 2pijmikexrxp8 -2pijmikexrxp8 -2pijmikexrxp9
|   \\36 3w5e11264sgsf 3w5e11264sgsg 1y2p0ij32e8e7 1y2p0ij32e8e8 -1y2p0ij32e8e8 -1y2p0ij32e8e9

[void]rejected<T>(result<T>: r, i32: code, string: text)
|   if r.ok: fail("accepted " + text)
|   assert(r.code == code, text + ": code " + r.code + ", " + r.error)

[void]width8(i32: base)
|   array<i64> list1 = [-128->i64, -1->i64, 0->i64, 1->i64, 127->i64]
|   for value in list1
|   |   string text = fmt.int(value, base)
|   |   assert(parse.int8Base(text, base).value->i64 == value, text)
|   |   assert(parse.int8Base(strings.upper(text), base).value->i64 == value, text)
|   |   i8 small = value->i8
|   |   assert_eq(fmt.int(small, base), text)
|   array<u64> list2 = [0->u64, 1->u64, 255->u64]
|   for value in list2
|   |   string text = fmt.uint(value, base)
|   |   assert(parse.uint8Base(text, base).value->u64 == value, text)
|   |   u8 small = value->u8
|   |   assert_eq(fmt.uint(small, base), text)
|   array<i64> list3 = [-129->i64, 128->i64]
|   for value in list3
|   |   string text = fmt.int(value, base)
|   |   rejected(parse.int8Base(text, base), 2, text)
|   array<i64> list4 = [-1->i64, 256->i64]
|   for value in list4
|   |   string text = fmt.int(value, base)
|   |   rejected(parse.uint8Base(text, base), 2, text)

[void]width16(i32: base)
|   array<i64> list5 = [-32768->i64, -1->i64, 0->i64, 1->i64, 32767->i64]
|   for value in list5
|   |   string text = fmt.int(value, base)
|   |   assert(parse.int16Base(text, base).value->i64 == value, text)
|   |   assert(parse.int16Base(strings.upper(text), base).value->i64 == value, text)
|   |   i16 small = value->i16
|   |   assert_eq(fmt.int(small, base), text)
|   array<u64> list6 = [0->u64, 1->u64, 65535->u64]
|   for value in list6
|   |   string text = fmt.uint(value, base)
|   |   assert(parse.uint16Base(text, base).value->u64 == value, text)
|   |   u16 small = value->u16
|   |   assert_eq(fmt.uint(small, base), text)
|   array<i64> list7 = [-32769->i64, 32768->i64]
|   for value in list7
|   |   string text = fmt.int(value, base)
|   |   rejected(parse.int16Base(text, base), 2, text)
|   array<i64> list8 = [-1->i64, 65536->i64]
|   for value in list8
|   |   string text = fmt.int(value, base)
|   |   rejected(parse.uint16Base(text, base), 2, text)

[void]width32(i32: base)
|   array<i64> list9 = [-2147483648->i64, -1->i64, 0->i64, 1->i64, 2147483647->i64]
|   for value in list9
|   |   string text = fmt.int(value, base)
|   |   assert(parse.int32Base(text, base).value->i64 == value, text)
|   |   assert(parse.int32Base(strings.upper(text), base).value->i64 == value, text)
|   |   i32 small = value->i32
|   |   assert_eq(fmt.int(small, base), text)
|   array<u64> list10 = [0->u64, 1->u64, 4294967295->u64]
|   for value in list10
|   |   string text = fmt.uint(value, base)
|   |   assert(parse.uint32Base(text, base).value->u64 == value, text)
|   |   u32 small = value->u32
|   |   assert_eq(fmt.uint(small, base), text)
|   array<i64> list11 = [-2147483649->i64, 2147483648->i64]
|   for value in list11
|   |   string text = fmt.int(value, base)
|   |   rejected(parse.int32Base(text, base), 2, text)
|   array<i64> list12 = [-1->i64, 4294967296->i64]
|   for value in list12
|   |   string text = fmt.int(value, base)
|   |   rejected(parse.uint32Base(text, base), 2, text)

[void]width64(string: row)
|   array<string> edge = strings.split(row, " ")
|   i32 base = parse.int32(edge[0]).value
|   u64 top = bnot 0->u64
|   i64 high = 9223372036854775807
|   i64 low = -9223372036854775807 - 1
|   assert_eq(fmt.uint(top, base), edge[1])
|   assert(parse.uint64Base(edge[1], base).value == top, edge[1])
|   rejected(parse.uint64Base(edge[2], base), 2, edge[2])
|   rejected(parse.uint64Base("-1", base), 2, "-1")
|   assert_eq(fmt.int(high, base), edge[3])
|   assert(parse.int64Base(edge[3], base).value == high, edge[3])
|   rejected(parse.int64Base(edge[4], base), 2, edge[4])
|   assert_eq(fmt.int(low, base), edge[5])
|   assert(parse.int64Base(edge[5], base).value == low, edge[5])
|   assert(parse.int64Base(strings.upper(edge[5]), base).value == low, edge[5])
|   rejected(parse.int64Base(edge[6], base), 2, edge[6])

[void]decimal()
|   assert_eq(cstr(parse.int8("127").value), "127")
|   assert_eq(cstr(parse.int8("-128").value), "-128")
|   rejected(parse.int8("128"), 2, "128")
|   rejected(parse.int8("-129"), 2, "-129")
|   rejected(parse.int8("1270"), 2, "1270")
|   assert_eq(cstr(parse.int16("32767").value), "32767")
|   assert_eq(cstr(parse.int16("-32768").value), "-32768")
|   rejected(parse.int16("32768"), 2, "32768")
|   rejected(parse.int16("-32769"), 2, "-32769")
|   rejected(parse.int16("327670"), 2, "327670")
|   assert_eq(cstr(parse.int32("2147483647").value), "2147483647")
|   assert_eq(cstr(parse.int32("-2147483648").value), "-2147483648")
|   rejected(parse.int32("2147483648"), 2, "2147483648")
|   rejected(parse.int32("-2147483649"), 2, "-2147483649")
|   rejected(parse.int32("21474836470"), 2, "21474836470")
|   assert_eq(cstr(parse.int64("9223372036854775807").value), "9223372036854775807")
|   assert_eq(cstr(parse.int64("-9223372036854775808").value), "-9223372036854775808")
|   rejected(parse.int64("9223372036854775808"), 2, "9223372036854775808")
|   rejected(parse.int64("-9223372036854775809"), 2, "-9223372036854775809")
|   rejected(parse.int64("92233720368547758070"), 2, "92233720368547758070")
|   assert_eq(cstr(parse.uint8("255").value), "255")
|   assert_eq(cstr(parse.uint8("0").value), "0")
|   rejected(parse.uint8("256"), 2, "256")
|   rejected(parse.uint8("-1"), 2, "-1")
|   rejected(parse.uint8("2550"), 2, "2550")
|   assert_eq(cstr(parse.uint16("65535").value), "65535")
|   assert_eq(cstr(parse.uint16("0").value), "0")
|   rejected(parse.uint16("65536"), 2, "65536")
|   rejected(parse.uint16("-1"), 2, "-1")
|   rejected(parse.uint16("655350"), 2, "655350")
|   assert_eq(cstr(parse.uint32("4294967295").value), "4294967295")
|   assert_eq(cstr(parse.uint32("0").value), "0")
|   rejected(parse.uint32("4294967296"), 2, "4294967296")
|   rejected(parse.uint32("-1"), 2, "-1")
|   rejected(parse.uint32("42949672950"), 2, "42949672950")
|   assert_eq(cstr(parse.uint64("18446744073709551615").value), "18446744073709551615")
|   assert_eq(cstr(parse.uint64("0").value), "0")
|   rejected(parse.uint64("18446744073709551616"), 2, "18446744073709551616")
|   rejected(parse.uint64("-1"), 2, "-1")
|   rejected(parse.uint64("184467440737095516150"), 2, "184467440737095516150")

[void]syntax(string: text)
|   rejected(parse.int8(text), 1, text)
|   rejected(parse.int16(text), 1, text)
|   rejected(parse.int32(text), 1, text)
|   rejected(parse.int64(text), 1, text)
|   rejected(parse.uint8(text), 1, text)
|   rejected(parse.uint16(text), 1, text)
|   rejected(parse.uint32(text), 1, text)
|   rejected(parse.uint64(text), 1, text)

[void]base(i32: base)
|   rejected(parse.int32Base("0", base), 3, "base " + base)
|   rejected(parse.uint64Base("", base), 3, "base " + base)

[i32]main()
|   for base in range(2, 37)
|   |   width8(base)
|   |   width16(base)
|   |   width32(base)
|   array<string> edges = strings.split(EDGES, "\n")
|   assert_eq(len(edges), 35)
|   for row in edges
|   |   width64(row)
|   decimal()
|   array<string> list13 = ["", "+", "-", "+-1", "--1", " 1", "1 ", "1 2", "\n1", "0x10", "1_000", "1,000", "1.0", "1e3", "a", "9x", "٣"]
|   for text in list13
|   |   syntax(text)
|   array<i32> list14 = [-2147483647 - 1, -1, 0, 1, 37, 2147483647]
|   for wrong in list14
|   |   base(wrong)
|   rejected(parse.int32Base("2", 2), 1, "2")
|   rejected(parse.int32Base("z", 35), 1, "z")
|   rejected(parse.int32Base("0x1f", 16), 1, "0x1f")
|   assert(parse.int32Base("0x1f", 36).value == 33 * 1296 + 51, "x is a digit in base 36")
|   assert(parse.uint8("-0").value == 0 and parse.uint8("+7").value == 7 and parse.int8("-0").value == 0, "signs")
|   assert(parse.uint8("0000000000000000000000000255").value == 255, "leading zeros")
|   // Сообщается первая ошибка слева направо
|   string long = "99999999999999999999999x"
|   rejected(parse.int8(long), 2, long)
|   rejected(parse.int16(long), 2, long)
|   rejected(parse.int32(long), 2, long)
|   rejected(parse.int64(long), 2, long)
|   rejected(parse.uint8(long), 2, long)
|   rejected(parse.uint16(long), 2, long)
|   rejected(parse.uint32(long), 2, long)
|   rejected(parse.uint64(long), 2, long)
|   assert_eq(parse.uint8("256").error, "integer is outside u8 range")
|   assert_eq(parse.int64Base("9", 8).error, "expected an integer in base 8")
|   echo("integers ok")
|   return 0
