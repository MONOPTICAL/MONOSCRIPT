// UTF-8 by code points. A string holds bytes, and every offset here counts bytes, as in len, s[i] and strings.substr.
// Case and normalization are in mono.text.unicode
use mono.core.strings

// Text by code points. Every offset counts bytes, as in len and s[i]
[namespace]utf8
|   // What a broken byte turns into where a function cannot fail: U+FFFD
|   const i32 REPLACEMENT = 65533
|
|   // The first byte from which the text is not UTF-8, -1 if all of it is
|   [i32]errorAt(string: text) @pure
|   |   return ms_utf8_error(text)
|
|   // Whether the whole text is correct UTF-8
|   [i1]isValid(string: text) @pure
|   |   return ms_utf8_error(text) < 0
|
|   // The bytes of the text as a new array
|   [array<u8>]toBytes(string: text)
|   |   return ms_bytes_from_string(text)
|
|   // An error for broken UTF-8 and for a zero byte, which a string cannot hold
|   [result<string>]fromBytes(array<u8>: data)
|   |   return ms_bytes_to_string(data)
|
|   // ---------- Code points ----------
|
|   [i32]byteAt(string: text, i32: offset) @pure @private
|   |   if offset < 0 or offset >= len(text): return -1
|   |   return text[offset]->i32
|
|   [i1]isTail(i32: byte) @pure @private
|   |   return byte >= 128 and byte < 192
|
|   // Bytes of the code point that starts here, 0 if the bytes here are not one
|   [i32]sizeAt(string: text, i32: offset) @pure @private
|   |   ensures result >= 0 and result <= 4
|   |   i32 first = byteAt(text, offset)
|   |   if first < 0: return 0
|   |   if first < 128: return 1
|   |   if first < 194 or first > 244: return 0
|   |   i32 second = byteAt(text, offset + 1)
|   |   if !isTail(second): return 0
|   |   if first < 224: return 2
|   |   // Long forms of short characters, surrogates and everything above U+10FFFF
|   |   if first == 224 and second < 160: return 0
|   |   if first == 237 and second > 159: return 0
|   |   if first == 240 and second < 144: return 0
|   |   if first == 244 and second > 143: return 0
|   |   if !isTail(byteAt(text, offset + 2)): return 0
|   |   if first < 240: return 3
|   |   if !isTail(byteAt(text, offset + 3)): return 0
|   |   return 4
|
|   // The code point that starts at this byte. REPLACEMENT inside a character, at a broken byte and outside the text
|   [i32]at(string: text, i32: offset) @pure
|   |   i32 size = sizeAt(text, offset)
|   |   i32 first = byteAt(text, offset)
|   |   if size == 0: return utf8.REPLACEMENT
|   |   if size == 1: return first
|   |   i32 second = byteAt(text, offset + 1) band 63
|   |   if size == 2: return ((first band 31) shl 6) bor second
|   |   i32 third = byteAt(text, offset + 2) band 63
|   |   if size == 3: return ((first band 15) shl 12) bor (second shl 6) bor third
|   |   return ((first band 7) shl 18) bor (second shl 12) bor (third shl 6) bor (byteAt(text, offset + 3) band 63)
|
|   // Where the next code point starts. A broken byte counts as one, so a loop always moves on:
|   // i32 i = 0; while i < len(text): i32 c = utf8.at(text, i); i = utf8.next(text, i)
|   [i32]next(string: text, i32: offset) @pure
|   |   if offset < 0: return 0
|   |   if offset >= len(text): return len(text)
|   |   i32 size = sizeAt(text, offset)
|   |   if size == 0: return offset + 1
|   |   if size > len(text) - offset: return len(text)
|   |   return offset + size
|
|   // Where the previous code point starts, 0 at the start of the text
|   [i32]previous(string: text, i32: offset) @pure
|   |   if offset > len(text): return len(text)
|   |   for back in range(1, 5)
|   |   |   if back <= offset and sizeAt(text, offset - back) == back: return offset - back
|   |   if offset <= 0: return 0
|   |   return offset - 1
|
|   // The number of code points. A broken byte counts as one. An accent written separately is a code point of its own
|   [i32]count(string: text) @pure
|   |   i32 found = 0
|   |   i32 i = 0
|   |   while i < len(text)
|   |   |   i = next(text, i)
|   |   |   found += 1
|   |   return found
|
|   // All code points as numbers. A broken byte gives REPLACEMENT
|   [array<i32>]points(string: text) @pure
|   |   array<i32> found = []
|   |   i32 i = 0
|   |   while i < len(text)
|   |   |   if len(found) < 2147483647: push(found, at(text, i))
|   |   |   i = next(text, i)
|   |   return found
|
|   // Zero, surrogates and numbers above 1114111 (U+10FFFF) are errors
|   [result<string>]encode(i32: point)
|   |   if point <= 0 or point > 1114111 or (point >= 55296 and point <= 57343): return err(1, "utf8: " + point + " is not a character")
|   |   array<char> out = []
|   |   put(out, point)
|   |   return ok(cstr(out))
|
|   // Text from code points. Error code 1 is a number that is not a character, 2 is a text that is too long
|   [result<string>]fromPoints(array<i32>: points)
|   |   StringBuilder out = StringBuilder()
|   |   for point in points
|   |   |   string piece = encode(point)?
|   |   |   if !out.fits(len(piece)): return err(2, "utf8: text is too long")
|   |   |   out.append(piece)
|   |   return ok(out.build())
|
|   [void]put(array<char>: out, i32: point) @private
|   |   if len(out) > 2147483640: return
|   |   if point < 128
|   |   |   push(out, point->char)
|   |   |   return
|   |   if point < 2048: push(out, (192 bor (point shr 6))->char)
|   |   else
|   |   |   if point < 65536: push(out, (224 bor (point shr 12))->char)
|   |   |   else
|   |   |   |   push(out, (240 bor (point shr 18))->char)
|   |   |   |   push(out, (128 bor ((point shr 12) band 63))->char)
|   |   |   push(out, (128 bor ((point shr 6) band 63))->char)
|   |   push(out, (128 bor (point band 63))->char)
|
|   // ---------- Boundaries ----------
|
|   // Whether the text can be cut before this byte: not inside a character. The start and the end are boundaries
|   [i1]isBoundary(string: text, i32: offset) @pure
|   |   if offset < 0 or offset > len(text): return false
|   |   return floor(text, offset) == offset
|
|   // The nearest boundary at or before the offset
|   [i32]floor(string: text, i32: offset) @pure
|   |   if offset <= 0: return 0
|   |   if offset >= len(text): return len(text)
|   |   for back in range(1, 4)
|   |   |   if back <= offset and sizeAt(text, offset - back) > back: return offset - back
|   |   return offset
|
|   // The nearest boundary at or after the offset
|   [i32]ceil(string: text, i32: offset) @pure
|   |   i32 low = floor(text, offset)
|   |   if low >= offset or low >= len(text): return low
|   |   return next(text, low)
|
|   // Bytes [start, end). An error outside the text and inside a character
|   [result<string>]slice(string: text, i32: start, i32: end) @pure
|   |   if start < 0 or end < start or end > len(text): return err(1, "utf8: slice is outside the text")
|   |   if !isBoundary(text, start): return err(2, "utf8: byte " + start + " is inside a character")
|   |   if !isBoundary(text, end): return err(2, "utf8: byte " + end + " is inside a character")
|   |   return ok(strings.substr(text, start, end - start))
|
|   // The longest start of the text that fits into so many bytes and does not cut a character
|   [string]truncate(string: text, i32: maxBytes) @pure
|   |   i32 end = floor(text, maxBytes)
|   |   if end <= 0 or end > len(text): return ""
|   |   return strings.substr(text, 0, end)
|
|   // The byte where the code point with this number starts, counting from 0. Past the last one it is len(text)
|   [i32]offset(string: text, i32: number) @pure
|   |   i32 i = 0
|   |   for k in range(number)
|   |   |   if i >= len(text): return len(text)
|   |   |   i = next(text, i)
|   |   return i
|
|   // Up to count code points, starting with number start. Unlike slice it counts characters and takes O(start + count)
|   [string]substr(string: text, i32: start, i32: count) @pure
|   |   if start < 0 or count < 0: panic("utf8.substr: negative range")
|   |   i32 from = offset(text, start)
|   |   i32 end = from
|   |   for k in range(count)
|   |   |   if end >= len(text): break
|   |   |   end = next(text, end)
|   |   if from < 0 or end < from or end > len(text): return ""
|   |   return strings.substr(text, from, end - from)
|
|   // The same text with every broken byte replaced by U+FFFD
|   [string]repair(string: text)
|   |   if isValid(text): return text
|   |   Decoder all = Decoder()
|   |   all.lossy = true
|   |   result<string> start = all.write(ms_bytes_from_string(text))
|   |   result<string> end = all.finish()
|   |   if !start.ok or !end.ok: return ""
|   |   return start.value + end.value
|
|   // ---------- Decoding in parts ----------
|
|   // Turns bytes that come in parts into text. A character cut by the border of a part waits for the next one
|   [struct]Decoder
|   |   i1 lossy = false      // true: broken and zero bytes become U+FFFD instead of an error
|   |   i64 position = 0      // bytes decoded so far. After an error it is the number of the broken byte
|   |   array<u8> rest = [] @private
|   |   i1 failed = false @private
|   |
|   |   // The text that is complete by now, it can be empty. After an error every call fails
|   |   [result<string>]write(array<u8>: part)
|   |   |   return self.decode(part, false)
|   |
|   |   // The end of the data. Without lossy an unfinished character is an error. Then the decoder can start over
|   |   [result<string>]finish()
|   |   |   array<u8> nothing = []
|   |   |   string text = self.decode(nothing, true)?
|   |   |   self.position = 0
|   |   |   return ok(text)
|   |
|   |   [result<string>]decode(array<u8>: part, i1: last) @private
|   |   |   if self.failed: return err(1, "utf8: broken byte " + self.position)
|   |   |   array<u8> data = self.rest
|   |   |   ms_bytes_append(data, part)
|   |   |   array<char> out = []
|   |   |   i32 i = 0
|   |   |   while i >= 0 and i < len(data)
|   |   |   |   i32 size = utf8.sizeIn(data, i)
|   |   |   |   if size == 0 and !last: break
|   |   |   |   if size <= 0
|   |   |   |   |   if !self.lossy
|   |   |   |   |   |   self.failed = true
|   |   |   |   |   |   self.position += i->i64
|   |   |   |   |   |   return err(1, "utf8: broken byte " + self.position)
|   |   |   |   |   utf8.put(out, utf8.REPLACEMENT)
|   |   |   |   |   size = 1
|   |   |   |   else
|   |   |   |   |   for k in range(size)
|   |   |   |   |   |   i32 at = i + k
|   |   |   |   |   |   if at >= 0 and at < len(data) and len(out) < 2147483647: push(out, data[at]->char)
|   |   |   |   i += size
|   |   |   self.position += i->i64
|   |   |   self.rest = []
|   |   |   if i >= 0 and i < len(data): self.rest = ms_bytes_slice(data, i, len(data))
|   |   |   return ok(cstr(out))
|
|   [i32]byteIn(array<u8>: data, i32: offset) @pure @private
|   |   if offset < 0 or offset >= len(data): return -1
|   |   return data[offset]->i32
|
|   // Bytes of the code point that starts here. -1: these bytes are broken, 0: they may be the start of one
|   [i32]sizeIn(array<u8>: data, i32: offset) @pure @private
|   |   i32 first = byteIn(data, offset)
|   |   if first > 0 and first < 128: return 1
|   |   if first < 194 or first > 244: return -1
|   |   i32 low = 128
|   |   i32 high = 191
|   |   if first == 224: low = 160
|   |   if first == 237: high = 159
|   |   if first == 240: low = 144
|   |   if first == 244: high = 143
|   |   i32 size = 2
|   |   if first >= 224: size = 3
|   |   if first >= 240: size = 4
|   |   for k in range(1, size)
|   |   |   i32 byte = byteIn(data, offset + k)
|   |   |   if byte < 0: return 0
|   |   |   if byte < low or byte > high: return -1
|   |   |   low = 128
|   |   |   high = 191
|   |   return size
