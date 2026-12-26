// Bytes as text: hex, Base64 and Base64url (RFC 4648).
// The from functions accept only what the to functions can produce, so one value has one spelling.
// Error code 1 is a wrong character or length, the message names its byte. For text from people take fromBase64Loose
[namespace]encoding
|   // Two lower case digits for a byte
|   [string]toHex(array<u8>: data) @pure
|   |   if len(data) > 1073741823: panic("encoding: data is too long")
|   |   string digits = "0123456789abcdef"
|   |   array<char> out = make<char>(len(data) * 2)
|   |   for i in range(len(data))
|   |   |   i32 byte = data[i]->i32
|   |   |   i32 at = i * 2
|   |   |   if at < 0 or at + 1 >= len(out): break
|   |   |   out[at] = symbol(digits, byte / 16)
|   |   |   out[at + 1] = symbol(digits, byte % 16)
|   |   return cstr(out)
|
|   // Digits in any case, nothing between them
|   [result<array<u8>>]fromHex(string: text) @pure
|   |   if len(text) % 2 != 0: return err(1, "hex: odd number of digits")
|   |   array<u8> out = make<u8>(len(text) / 2)
|   |   for i in range(len(out))
|   |   |   i32 at = i * 2
|   |   |   if at < 0 or at + 1 >= len(text): break
|   |   |   i32 high = hexValue(text[at])
|   |   |   if high < 0: return err(1, "hex: wrong character at byte " + at)
|   |   |   i32 low = hexValue(text[at + 1])
|   |   |   if low < 0: return err(1, "hex: wrong character at byte " + (at + 1))
|   |   |   out[i] = (high * 16 + low)->u8
|   |   return ok(out)
|
|   // With "+", "/" and "=" to a multiple of four
|   [string]toBase64(array<u8>: data) @pure
|   |   if len(data) > 1610612730: panic("encoding: data is too long")
|   |   return written(data, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/", true)
|
|   // With "-" and "_" and without "=", for addresses, file names and tokens
|   [string]toBase64Url(array<u8>: data) @pure
|   |   if len(data) > 1610612730: panic("encoding: data is too long")
|   |   return written(data, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_", false)
|
|   // Bytes from Base64 with "+" and "/", padded with "=" to a multiple of four
|   [result<array<u8>>]fromBase64(string: text) @pure
|   |   if len(text) % 4 != 0: return err(1, "base64: length is not a multiple of 4")
|   |   i32 end = len(text)
|   |   if end > 0 and text[end - 1] == '=': end -= 1
|   |   if end > 0 and end < len(text) and text[end - 1] == '=': end -= 1
|   |   return read(text, end, '+', '/')
|
|   // Bytes from Base64url with "-" and "_", without "="
|   [result<array<u8>>]fromBase64Url(string: text) @pure
|   |   return read(text, len(text), '-', '_')
|
|   // Both alphabets, with "=" or without, spaces and line breaks anywhere. Mail and PEM files need this
|   [result<array<u8>>]fromBase64Loose(string: text) @pure
|   |   array<char> clean = []
|   |   i32 padding = 0
|   |   for i in range(len(text))
|   |   |   char c = text[i]
|   |   |   if c == ' ' or c == '\t' or c == '\n' or c == '\r': continue
|   |   |   if c == '='
|   |   |   |   padding += 1
|   |   |   |   if padding > 2: return err(1, "base64: wrong character at byte " + i)
|   |   |   |   continue
|   |   |   if c == '-': c = '+'
|   |   |   if c == '_': c = '/'
|   |   |   if padding > 0 or value(c, '+', '/') < 0: return err(1, "base64: wrong character at byte " + i)
|   |   |   if len(clean) < 2147483647: push(clean, c)
|   |   // Bits after the last byte mean nothing here, so clear them for the strict reader
|   |   i32 last = len(clean) - 1
|   |   if last >= 0 and last < len(clean)
|   |   |   i32 bits = value(clean[last], '+', '/')
|   |   |   string alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
|   |   |   if len(clean) % 4 == 2: clean[last] = symbol(alphabet, bits band 48)
|   |   |   if len(clean) % 4 == 3: clean[last] = symbol(alphabet, bits band 60)
|   |   return read(cstr(clean), len(clean), '+', '/')
|
|   [char]symbol(string: alphabet, i32: number) @pure @private
|   |   if number < 0 or number >= len(alphabet): return '='
|   |   return alphabet[number]
|
|   [i32]hexValue(char: c) @pure @private
|   |   if c >= '0' and c <= '9': return c->i32 - 48
|   |   if c >= 'a' and c <= 'f': return c->i32 - 87
|   |   if c >= 'A' and c <= 'F': return c->i32 - 55
|   |   return -1
|
|   [i32]value(char: c, char: plus, char: slash) @pure @private
|   |   if c >= 'A' and c <= 'Z': return c->i32 - 65
|   |   if c >= 'a' and c <= 'z': return c->i32 - 71
|   |   if c >= '0' and c <= '9': return c->i32 + 4
|   |   if c == plus: return 62
|   |   if c == slash: return 63
|   |   return -1
|
|   [i32]byteOr0(array<u8>: data, i32: i) @pure @private
|   |   if i < 0 or i >= len(data): return 0
|   |   return data[i]->i32
|
|   [string]written(array<u8>: data, string: alphabet, i1: padded) @pure @private
|   |   array<char> out = []
|   |   if len(data) <= 1610612730: reserve(out, len(data) / 3 * 4 + 4)
|   |   i32 i = 0
|   |   while i >= 0 and i < len(data) and len(out) < 2147483640
|   |   |   i32 left = len(data) - i
|   |   |   i32 bits = byteOr0(data, i) * 65536 + byteOr0(data, i + 1) * 256 + byteOr0(data, i + 2)
|   |   |   push(out, symbol(alphabet, bits / 262144))
|   |   |   push(out, symbol(alphabet, bits / 4096 % 64))
|   |   |   if left > 1: push(out, symbol(alphabet, bits / 64 % 64))
|   |   |   else if padded: push(out, '=')
|   |   |   if left > 2: push(out, symbol(alphabet, bits % 64))
|   |   |   else if padded: push(out, '=')
|   |   |   i += 3
|   |   return cstr(out)
|
|   // Reads text[0, end) without padding
|   [result<array<u8>>]read(string: text, i32: end, char: plus, char: slash) @pure @private
|   |   if end % 4 == 1: return err(1, "base64: the text is cut")
|   |   array<u8> out = []
|   |   i32 bits = 0
|   |   i32 have = 0
|   |   for i in range(end)
|   |   |   if i < 0 or i >= len(text): break
|   |   |   i32 part = value(text[i], plus, slash)
|   |   |   if part < 0: return err(1, "base64: wrong character at byte " + i)
|   |   |   bits = (bits * 64 + part) band 16777215
|   |   |   have += 6
|   |   |   if have >= 8
|   |   |   |   have -= 8
|   |   |   |   i32 byte = bits
|   |   |   |   if have == 4: byte = bits / 16
|   |   |   |   if have == 2: byte = bits / 4
|   |   |   |   if len(out) < 2147483647: push(out, byte->u8)
|   |   // Without this check "QQ" and "QR" would both be "A"
|   |   if have == 4 and bits % 16 != 0: return err(1, "base64: extra bits in the last character")
|   |   if have == 2 and bits % 4 != 0: return err(1, "base64: extra bits in the last character")
|   |   return ok(out)
