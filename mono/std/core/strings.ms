// Builds a long string from parts without copying the whole text each time, unlike += in a loop
[struct]StringBuilder
|   array<char> buffer = []
|
|   // An empty builder
|   [void]init()
|   |   return
|
|   // An empty builder with room for initialCapacity bytes
|   [void]init(i32: initialCapacity)
|   |   reserve(self.buffer, initialCapacity)
|
|   // A builder that starts with text
|   [void]init(string: text)
|   |   ensures len(self.buffer) == len(text)
|   |   resize(self.buffer, 0)
|   |   self.append(text)
|
|   // Whether n more bytes fit: a string is at most 2147483647 bytes long. Ask before append if the length is not known in advance
|   [i1]fits(i32: n) @pure
|   |   return n >= 0 and n <= 2147483647 - len(self.buffer)
|
|   // Adds text to the end. Panics if the string becomes too long
|   [void]append(string: text)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + len(text)
|   |   if len(text) > 2147483647 - len(self.buffer): panic("StringBuilder: string too long")
|   |   i32 start = len(self.buffer)
|   |   if len(text) == 0: return
|   |   resize(self.buffer, start + len(text))
|   |   copyInto(self.buffer, start, text)
|
|   // Adds one character to the end
|   [void]append(char: c)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + 1
|   |   push(self.buffer, c)
|
|   // Adds an array of characters to the end. Panics if the string becomes too long
|   [void]append(array<char>: chars)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + old(len(chars))
|   |   if len(chars) > 2147483647 - len(self.buffer): panic("StringBuilder: string too long")
|   |   i32 start = len(self.buffer)
|   |   i32 count = len(chars)
|   |   resize(self.buffer, start + count)
|   |   // Сохраняем исходную длину и при добавлении собственного буфера.
|   |   if count <= len(chars): copyInto(self.buffer, start, chars, 0, count)
|
|   // Adds one character to the end, the same as append
|   [void]appendChar(char: c)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + 1
|   |   push(self.buffer, c)
|
|   // Adds a line break
|   [void]appendLine()
|   |   ensures len(self.buffer) == old(len(self.buffer)) + 1
|   |   push(self.buffer, '\n')
|
|   // Adds text and a line break after it. Panics if the string becomes too long
|   [void]appendLine(string: text)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + len(text) + 1
|   |   if len(text) >= 2147483647 - len(self.buffer): panic("StringBuilder: string too long")
|   |   self.append(text)
|   |   self.appendLine()
|
|   // Makes room for n bytes in advance
|   [void]reserve(i32: n)
|   |   reserve(self.buffer, n)
|
|   // The number of bytes added so far
|   [i32]length() @pure
|   |   return len(self.buffer)
|
|   // How many bytes fit without a new allocation
|   [i32]capacity() @pure
|   |   return capacity(self.buffer)
|
|   // Removes the text, the allocated memory stays for the next one
|   [void]clear()
|   |   ensures len(self.buffer) == 0
|   |   resize(self.buffer, 0)
|
|   // The text as a string. It is a copy: later changes of the builder do not affect it
|   [string]build() @pure
|   |   return cstr(self.buffer)


// Text by bytes: positions and lengths count bytes, and letter case is ASCII only. For Unicode see mono.text.utf8 and mono.text.unicode
[namespace]strings
|   // lhs and rhs joined, the same as lhs + rhs
|   [string]concat(string: lhs, string: rhs) @pure
|   |   return scat(lhs, rhs)
|
|   // Offsets and lengths are in bytes
|   [string]substr(string: text, i32: start, i32: length) @pure
|   |   ensures len(result) == length
|   |   if start < 0 or length < 0 or start > len(text) or length > len(text) - start
|   |   |   panic("substr: range is outside the string")
|   |   if length == 0: return ""
|   |   array<char> chars = make<char>(length)
|   |   copyInto(chars, 0, text, start, length)
|   |   return cstr(chars)
|
|   [i32]matched(string: text, string: part, i32: start) @pure @private
|   |   if start < 0 or start > len(text): return 0
|   |   for i in range(len(part))
|   |   |   i32 at = start + i
|   |   |   if at < 0 or at >= len(text): return i 
|   |   |   if text[at] != part[i]: return i
|   |   return len(part)
|
|   [i32]findFrom(string: text, string: needle, i32: start) @pure @private
|   |   ensures result >= -1 and result <= len(text)
|   |   if start < 0 or start > len(text): return -1
|   |   if len(needle) == 0: return start
|   |   char first = needle[0]
|   |   char last = needle[len(needle) - 1]
|   |   i64 wasted = 0
|   |   for i in range(start, len(text) - len(needle) + 1)
|   |   |   if text[i] == first
|   |   |   |   i32 end = i + len(needle) - 1
|   |   |   |   if end >= 0 and end < len(text) and text[end] == last
|   |   |   |   |   i32 same = matched(text, needle, i)
|   |   |   |   |   if same == len(needle): return i
|   |   |   |   |   wasted += same
|   |   |   |   |   if wasted > 4 * ((i - start)->i64 + len(needle)): return findLinear(text, needle, i + 1)
|   |   return -1
|
|   [i32]findLinear(string: text, string: needle, i32: start) @pure @private
|   |   ensures result >= -1 and result <= len(text)
|   |   i32 size = len(needle)
|   |   if size == 0 or start < 0: return -1
|   |   array<i32> borders = make<i32>(size)
|   |   i32 k = 0
|   |   for i in range(1, size)
|   |   |   k = advance(needle, borders, k, needle[i])
|   |   |   if i >= len(borders): return -1      // never happens, Z3 needs it to prove the index
|   |   |   borders[i] = k
|   |   k = 0
|   |   for i in range(start, len(text))
|   |   |   k = advance(needle, borders, k, text[i])
|   |   |   if k == size and size <= i + 1: return i - size + 1      // always fits, Z3 needs it to prove ensures
|   |   return -1
|
|   [i32]advance(string: needle, array<i32>: borders, i32: before, char: c) @pure @private
|   |   i32 k = before
|   |   while k >= 0 and k < len(needle)
|   |   |   if needle[k] == c: return k + 1
|   |   |   i32 last = k - 1
|   |   |   if last < 0 or last >= len(borders): return 0
|   |   |   k = borders[last]                    
|   |   return 0
|
|   // The byte position where needle first occurs, or -1. An empty needle is found at 0
|   [i32]indexOf(string: text, string: needle) @pure
|   |   ensures result >= -1 and result <= len(text)
|   |   return findFrom(text, needle, 0)
|
|   // Whether text begins with prefix
|   [i1]startsWith(string: text, string: prefix) @pure
|   |   return matched(text, prefix, 0) == len(prefix)
|
|   // Whether text ends with suffix
|   [i1]endsWith(string: text, string: suffix) @pure
|   |   if len(suffix) > len(text): return false
|   |   return matched(text, suffix, len(text) - len(suffix)) == len(suffix)
|
|   // How many times part occurs without overlaps: "aa" occurs in "aaaa" 2 times. An empty part gives len(text) + 1
|   [i32]count(string: text, string: part) @pure
|   |   if len(part) == 0: return len(text) + 1
|   |   i32 found = 0
|   |   i32 at = findFrom(text, part, 0)
|   |   while at >= 0
|   |   |   found += 1
|   |   |   at = findFrom(text, part, at + len(part))
|   |   return found
|
|   // Whether text is not empty and has only the digits 0-9. A sign and a point do not pass, for them use mono.core.parse
|   [i1]isNumeric(string: text) @pure
|   |   i32 i = 0
|   |   if len(text) == 0 : return false
|   |   if text[0] == '+' or text[0] == '-' : i+=1
|   |   if len(text) > i and text[i] == '\0' : return false
|   |   for c in text
|   |   |   if c < '0' or c > '9'
|   |   |   |   return false
|   |   return true
|
|   // Whether text has only spaces, tabs and line breaks. true for an empty text
|   [i1]isSpace(string: text) @pure
|   |   for c in text
|   |   |   if c != ' ' and c != '\t' and c != '\n' and c != '\r'
|   |   |   |   return false
|   |   return true
|
|   // text without spaces, tabs and line breaks at both ends
|   [string]trim(string: text) @pure
|   |   ensures len(result) <= len(text)
|   |   i32 start = 0
|   |   i32 end = len(text) - 1
|   |   while start >= 0 and start <= end and end < len(text) and (text[start] == ' ' or text[start] == '\t' or text[start] == '\n' or text[start] == '\r')
|   |   |   start += 1
|   |   while end >= start
|   |   |   if end < 0 or end >= len(text): break
|   |   |   char c = text[end]
|   |   |   if c != ' ' and c != '\t' and c != '\n' and c != '\r': break
|   |   |   end -= 1
|   |   if start < 0 or end < start or end >= len(text): return ""
|   |   return substr(text, start, end - start + 1)
|
|   // The parts between separators, empty ones included: "a,,b" gives "a", "" and "b". An empty separator panics
|   [array<string>]split(string: text, string: separator) @pure
|   |   if len(separator) == 0: panic("split: empty delimiter")
|   |   array<string> parts = []
|   |   i32 start = 0
|   |   i32 end = findFrom(text, separator, 0)
|   |   while end >= start and end <= len(text)      // end past the text never happens, Z3 needs it to prove substr
|   |   |   if len(parts) < 2147483647: push(parts, substr(text, start, end - start))
|   |   |   start = end + len(separator)
|   |   |   if start < 0 or start > len(text): break
|   |   |   end = findFrom(text, separator, start)
|   |   if start >= 0 and start <= len(text) and len(parts) < 2147483647: push(parts, substr(text, start, len(text) - start))
|   |   return parts
|
|   // Joins parts with separator between them, the opposite of split. Fast for many parts, unlike += in a loop
|   [string]join(array<string>: parts, string: separator) @pure
|   |   return joinRange(parts, separator, 0, len(parts))
|
|   // Делит пополам, чтобы каждая буква копировалась log k раз
|   [string]joinRange(array<string>: parts, string: separator, i32: lo, i32: hi) @pure @private
|   |   if lo < 0 or lo >= hi or hi > len(parts): return ""
|   |   if hi - lo == 1: return parts[lo]
|   |   i32 middle = lo + (hi - lo) / 2
|   |   return joinRange(parts, separator, lo, middle) + separator + joinRange(parts, separator, middle, hi)
|
|   // The bytes in reverse order. Breaks characters outside ASCII
|   [string]reverse(string: text) @pure
|   |   ensures len(result) == len(text)
|   |   const i32 n = len(text)
|   |   array<char> chars = make<char>(n)
|   |   for i in range(0, n)
|   |   |   chars[i] = text[n - i - 1]
|   |   return cstr(chars)
|
|   // A-Z become a-z, other characters stay. For all languages use unicode.lower
|   [string]lower(string: text) @pure
|   |   ensures len(result) == len(text)
|   |   string result = ""
|   |   for c in text
|   |   |   if c >= 'A' and c <= 'Z'
|   |   |   |   result += (c->i32 + 32)->char
|   |   |   else
|   |   |   |   result += c
|   |   return result
|
|   // a-z become A-Z, other characters stay. For all languages use unicode.upper
|   [string]upper(string: text) @pure
|   |   ensures len(result) == len(text)
|   |   string result = ""
|   |   for c in text
|   |   |   if c >= 'a' and c <= 'z'
|   |   |   |   result += (c->i32 - 32)->char
|   |   |   else
|   |   |   |   result += c
|   |   return result
|
|   // The bytes of the text as a new array of char
|   [array<char>]toArray(string: text) @pure
|   |   ensures len(result) == len(text)
|   |   const i32 n = len(text)
|   |   array<char> result = make<char>(n)
|   |   copyInto(result, 0, text)
|   |   return result
