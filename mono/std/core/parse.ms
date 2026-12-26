// Text to numbers. Error codes: 1 is wrong notation, 2 is a number that does not fit in the type, 3 is a base outside 2..36.
// Spaces, prefixes such as 0x and digit separators are never accepted. The full rules are in LANGUAGE.md, Parsing numbers
[namespace]parse
|   // A decimal i32 from the whole text
|   [result<i32>]int32(string: text) @pure
|   |   return toInt(text)
|
|   // A decimal i8 from the whole text
|   [result<i8>]int8(string: text) @pure
|   |   return int8Base(text, 10)
|
|   // An i8 written in a base from 2 to 36, letters in any case
|   [result<i8>]int8Base(string: text, i32: base) @pure
|   |   return ok(signed(text, magnitude(text, base, 127->u64, 127->u64 + 1->u64, "i8")?)->i8)
|
|   // A decimal i16 from the whole text
|   [result<i16>]int16(string: text) @pure
|   |   return int16Base(text, 10)
|
|   // An i16 written in a base from 2 to 36, letters in any case
|   [result<i16>]int16Base(string: text, i32: base) @pure
|   |   return ok(signed(text, magnitude(text, base, 32767->u64, 32767->u64 + 1->u64, "i16")?)->i16)
|
|   // An i32 written in a base from 2 to 36, letters in any case
|   [result<i32>]int32Base(string: text, i32: base) @pure
|   |   return ok(signed(text, magnitude(text, base, 2147483647->u64, 2147483647->u64 + 1->u64, "i32")?)->i32)
|
|   // A decimal i64 from the whole text
|   [result<i64>]int64(string: text) @pure
|   |   return int64Base(text, 10)
|
|   // An i64 written in a base from 2 to 36, letters in any case
|   [result<i64>]int64Base(string: text, i32: base) @pure
|   |   return ok(signed(text, magnitude(text, base, 9223372036854775807->u64, 9223372036854775807->u64 + 1->u64, "i64")?))
|
|   // A decimal u8 from the whole text
|   [result<u8>]uint8(string: text) @pure
|   |   return uint8Base(text, 10)
|
|   // A u8 written in a base from 2 to 36, letters in any case
|   [result<u8>]uint8Base(string: text, i32: base) @pure
|   |   u64 value = magnitude(text, base, 255->u64, 0->u64, "u8")?
|   |   return ok(value->u8)
|
|   // A decimal u16 from the whole text
|   [result<u16>]uint16(string: text) @pure
|   |   return uint16Base(text, 10)
|
|   // A u16 written in a base from 2 to 36, letters in any case
|   [result<u16>]uint16Base(string: text, i32: base) @pure
|   |   u64 value = magnitude(text, base, 65535->u64, 0->u64, "u16")?
|   |   return ok(value->u16)
|
|   // A decimal u32 from the whole text
|   [result<u32>]uint32(string: text) @pure
|   |   return uint32Base(text, 10)
|
|   // A u32 written in a base from 2 to 36, letters in any case
|   [result<u32>]uint32Base(string: text, i32: base) @pure
|   |   u64 value = magnitude(text, base, 4294967295->u64, 0->u64, "u32")?
|   |   return ok(value->u32)
|
|   // A decimal u64 from the whole text
|   [result<u64>]uint64(string: text) @pure
|   |   return uint64Base(text, 10)
|
|   // A u64 written in a base from 2 to 36, letters in any case
|   [result<u64>]uint64Base(string: text, i32: base) @pure
|   |   u64 value = magnitude(text, base, bnot 0->u64, 0->u64, "u64")?
|   |   return ok(value)
|
|   // A decimal float, with an exponent if needed: "1.5", "2e-3". "nan" and "inf" are accepted too
|   [result<float>]float32(string: text) @pure
|   |   if !isFloat(text): return err(1, "expected a number")
|   |   float value = ms_parse_f32(text)
|   |   if value - value != 0.0 and hasDigit(text): return err(2, "number is outside float range")
|   |   return ok(value)
|
|   // A decimal f64, with an exponent if needed: "1.5", "2e-3". "nan" and "inf" are accepted too
|   [result<f64>]float64(string: text) @pure
|   |   if !isFloat(text): return err(1, "expected a number")
|   |   f64 value = ms_parse_f64(text)
|   |   if value - value != 0.0 and hasDigit(text): return err(2, "number is outside f64 range")
|   |   return ok(value)
|
|   // Exactly "true" or "false", anything else is an error with code 1
|   [result<i1>]bool(string: text) @pure
|   |   if text == "true": return ok(true)
|   |   if text == "false": return ok(false)
|   |   return err(1, "expected true or false")
|
|   // Модуль целого со знаком. Предел свой для каждого знака: у i8 это 127 и 128, у беззнаковых минус допускает только ноль.
|   // Ошибка первая слева направо, как у toInt: у слишком длинного числа с мусором в конце это 2, а не 1
|   [result<u64>]magnitude(string: text, i32: base, u64: most, u64: mostNegative, string: name) @pure @private
|   |   if base < 2 or base > 36: return err(3, "base must be from 2 to 36")
|   |   i32 start = 0
|   |   u64 limit = most
|   |   if len(text) > 0
|   |   |   if text[0] == '-': limit = mostNegative
|   |   |   if text[0] == '-' or text[0] == '+': start = 1
|   |   if start >= len(text): return err(1, expected(base))
|   |   u64 scale = base->u64
|   |   u64 value = 0->u64
|   |   for i in range(start, len(text))
|   |   |   i32 digit = digitOf(text[i])
|   |   |   if digit < 0 or digit >= base: return err(1, expected(base))
|   |   |   u64 step = digit->u64
|   |   |   if step > limit or value > (limit - step) / scale: return err(2, "integer is outside " + name + " range")
|   |   |   value = value * scale + step
|   |   return ok(value)
|
|   [i64]signed(string: text, u64: value) @pure @private
|   |   if len(text) > 0 and text[0] == '-': return (0->u64 - value)->i64
|   |   return value->i64
|
|   [string]expected(i32: base) @pure @private
|   |   if base == 10: return "expected a decimal integer"
|   |   return "expected an integer in base " + base
|
|   // Не цифра и не латинская буква: -1
|   [i32]digitOf(char: c) @pure @private
|   |   if c >= '0' and c <= '9': return c->i32 - 48
|   |   if c >= 'a' and c <= 'z': return c->i32 - 87
|   |   if c >= 'A' and c <= 'Z': return c->i32 - 55
|   |   return -1
|
|   [i32]skipDigits(string: text, i32: start) @pure @private
|   |   ensures result >= start
|   |   i32 at = start
|   |   while at >= start and at >= 0 and at < len(text)
|   |   |   if text[at] < '0' or text[at] > '9': return at
|   |   |   at += 1
|   |   return at
|
|   [i32]skipSign(string: text, i32: start) @pure @private
|   |   ensures result == start or result == start + 1
|   |   if start >= 0 and start < len(text)
|   |   |   if text[start] == '-' or text[start] == '+': return start + 1
|   |   return start
|
|   // Бесконечность, полученная из цифр, это переполнение, а записанная словом это значение
|   [i1]hasDigit(string: text) @pure @private
|   |   for c in text
|   |   |   if c >= '0' and c <= '9': return true
|   |   return false
|
|   // strtod понимает больше, чем нужно (пробелы, 0x1p3, nan(...)), поэтому запись проверяется здесь
|   [i1]isFloat(string: text) @pure @private
|   |   i32 start = skipSign(text, 0)
|   |   i32 at = skipDigits(text, start)
|   |   i32 digits = at - start
|   |   if at >= 0 and at < len(text)
|   |   |   if text[at] == '.'
|   |   |   |   i32 fraction = at + 1
|   |   |   |   at = skipDigits(text, fraction)
|   |   |   |   digits += at - fraction
|   |   if digits == 0: return isWord(text, start, "nan") or isWord(text, start, "inf") or isWord(text, start, "infinity")
|   |   if at >= 0 and at < len(text)
|   |   |   if text[at] == 'e' or text[at] == 'E'
|   |   |   |   i32 power = skipSign(text, at + 1)
|   |   |   |   at = skipDigits(text, power)
|   |   |   |   if at == power: return false
|   |   return at == len(text)
|
|   // Остаток text с позиции start это word без учёта регистра. word из строчных латинских букв
|   [i1]isWord(string: text, i32: start, string: word) @pure @private
|   |   if start < 0 or len(text) - start != len(word): return false
|   |   for i in range(len(word))
|   |   |   i32 at = start + i
|   |   |   if at < 0 or at >= len(text): return false
|   |   |   if digitOf(text[at]) != digitOf(word[i]): return false
|   |   return true
