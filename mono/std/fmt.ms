// Запись чисел и выравнивание. Обычная десятичная и кратчайшая вещественная запись это встроенная cstr(x)
use mono.core.strings

// Numbers and text of a given form and width
[namespace]fmt
|   // An integer in a base from 2 to 36: lower case letters, a minus before the digits (-ff), no prefix.
|   // Smaller signed types widen by themselves. Another base panics
|   [string]int(i64: value, i32: base) @pure
|   |   checkBase(base)
|   |   if value < 0: return digits(0->u64 - value->u64, base, 1)
|   |   return digits(value->u64, base, 0)
|
|   // An unsigned integer in a base from 2 to 36: lower case letters, no prefix. Another base panics
|   [string]uint(u64: value, i32: base) @pure
|   |   checkBase(base)
|   |   return digits(value, base, 0)
|
|   // Exactly precision digits after the point, from 0 to 1074, without an exponent. Halves go to the even digit
|   [string]fixed(f64: value, i32: precision) @pure
|   |   if precision < 0 or precision > 1074: panic("fmt.fixed: precision must be from 0 to 1074")
|   |   return ms_fmt_fixed(value, precision)
|
|   // Adds spaces after the text up to width. Width counts UTF-8 characters and not bytes, a longer text is not cut
|   [string]left(string: text, i32: width) @pure
|   |   return left(text, width, ' ')
|
|   // Adds fill after the text up to width characters
|   [string]left(string: text, i32: width, char: fill) @pure
|   |   return text + run(fill, missing(text, width))
|
|   // Adds spaces before the text up to width. Width counts UTF-8 characters and not bytes, a longer text is not cut
|   [string]right(string: text, i32: width) @pure
|   |   return right(text, width, ' ')
|
|   // Adds fill before the text up to width characters
|   [string]right(string: text, i32: width, char: fill) @pure
|   |   return run(fill, missing(text, width)) + text
|
|   // Adds spaces on both sides up to width characters. An odd one goes to the right
|   [string]center(string: text, i32: width) @pure
|   |   return center(text, width, ' ')
|
|   // Adds fill on both sides up to width characters. An odd one goes to the right
|   [string]center(string: text, i32: width, char: fill) @pure
|   |   i32 count = missing(text, width)
|   |   return run(fill, count / 2) + text + run(fill, count - count / 2)
|
|   // Adds zeros after the sign up to width characters: "-5" to width 4 is "-005"
|   [string]zeros(string: text, i32: width) @pure
|   |   string fill = run('0', missing(text, width))
|   |   if len(text) > 0
|   |   |   if text[0] == '-' or text[0] == '+'
|   |   |   |   return cstr(text[0]) + fill + strings.substr(text, 1, len(text) - 1)
|   |   return fill + text
|
|   // Отдельно и первой строкой: так MONOSAFE спрашивает это условие с того, кто зовёт fmt
|   [void]checkBase(i32: base) @pure @private
|   |   if base < 2 or base > 36: panic("fmt: base must be from 2 to 36")
|
|   [string]digits(u64: value, i32: base, i32: sign) @pure @private
|   |   if base < 2 or sign < 0 or sign > 1: return ""
|   |   u64 scale = base->u64
|   |   i32 size = sign + 1
|   |   u64 rest = value / scale
|   |   while rest > 0->u64 and size < 65
|   |   |   size += 1
|   |   |   rest = rest / scale
|   |   array<char> out = make<char>(size)
|   |   out[0] = '-'
|   |   rest = value
|   |   for i in range(size - sign)
|   |   |   i32 digit = (rest % scale)->i32
|   |   |   rest = rest / scale
|   |   |   if digit < 10: out[size - 1 - i] = (digit + 48)->char
|   |   |   else: out[size - 1 - i] = (digit + 87)->char
|   |   return cstr(out)
|
|   // Сколько символов не хватает до ширины. Байты 0x80..0xBF продолжают символ и не считаются
|   [i32]missing(string: text, i32: width) @pure @private
|   |   ensures result >= 0
|   |   i32 count = width
|   |   for c in text
|   |   |   if count <= 0: return 0
|   |   |   if (c->i32 band 192) != 128: count -= 1
|   |   if count < 0: return 0
|   |   return count
|
|   [string]run(char: fill, i32: count) @pure @private
|   |   if count <= 0: return ""
|   |   array<char> out = make<char>(count)
|   |   for i in range(count)
|   |   |   out[i] = fill
|   |   return cstr(out)
