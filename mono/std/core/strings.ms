// Own name, so a program can still declare [extern]libc.
// @pure: each reads only its arguments, and memcpy here always writes into a fresh local array.
[extern]ms_strings_libc("c")
|   [ptr<void>]memcpy(ptr<void>: dst, ptr<void>: src, usize: n) @pure
|   [i32]memcmp(ptr<void>: lhs, ptr<void>: rhs, usize: n) @pure
|   [ptr<char>]strstr(ptr<char>: haystack, ptr<char>: needle) @pure

[struct]StringBuilder
|   array<char> buffer = []
|
|   [void]init()
|   |   return
|
|   [void]init(i32: initialCapacity)
|   |   reserve(self.buffer, initialCapacity)
|
|   [void]init(string: text)
|   |   self.buffer = toArray(text)
|
|   [void]append(string: text)
|   |   i32 start = len(self.buffer)
|   |   i32 count = len(text)
|   |   if count == 0: return
|   |   if count > 2147483647 - start
|   |   |   panic("StringBuilder: string too long")
|   |   resize(self.buffer, start + count)
|   |   // data(string) это ptr<char>, а copyInto принимает только массив. Копируем байты напрямую.
|   |   unsafe
|   |   |   ms_strings_libc.memcpy(ptrAdd(data(self.buffer), start), data(text), count->usize)
|   
|   [void]append(char: c)
|   |   push(self.buffer, c)
|
|   [void]append(array<char>: chars)
|   |   i32 start = len(self.buffer)
|   |   i32 count = len(chars)
|   |   if count > 2147483647 - start
|   |   |   panic("StringBuilder: string too long")
|   |   resize(self.buffer, start + count)
|   |   // Сохраняем исходную длину и при добавлении собственного буфера.
|   |   copyInto(self.buffer, start, chars, 0, count)
|
|   [void]appendChar(char: c)
|   |   push(self.buffer, c)
|
|   [void]appendLine()
|   |   push(self.buffer, '\n')
|
|   [void]appendLine(string: text)
|   |   self.append(text)
|   |   self.appendLine()
|
|   [void]reserve(i32: n)
|   |   reserve(self.buffer, n)
|
|   [i32]length() @pure
|   |   return len(self.buffer)
|
|   [i32]capacity() @pure
|   |   return capacity(self.buffer)
|
|   [void]clear()
|   |   resize(self.buffer, 0)
|
|   // cstr копирует байты. Готовая строка не зависит от дальнейших изменений буфера.
|   [string]build() @pure
|   |   return cstr(self.buffer)


[namespace]strings
|   [string]concat(string: lhs, string: rhs) @pure
|   |   return scat(lhs, rhs)
|
|   // Offsets and lengths are in bytes
|   [string]substr(string: text, i32: start, i32: length) @pure
|   |   if start < 0 or length < 0 or start > len(text) or length > len(text) - start
|   |   |   panic("substr: range is outside the string")
|   |   if length == 0: return ""
|   |   array<char> chars = make<char>(length)
|   |   unsafe
|   |   |   ms_strings_libc.memcpy(data(chars), ptrAdd(data(text), start), length->usize)
|   |   return cstr(chars)
|
|   [i32]indexOf(string: text, string: needle) @pure
|   |   unsafe
|   |   |   const ptr<char> found = ms_strings_libc.strstr(data(text), data(needle))
|   |   |   if ptrNull(found): return -1
|   |   |   return (found - data(text))->i32
|
|   [i1]startsWith(string: text, string: prefix) @pure
|   |   if len(prefix) > len(text): return false
|   |   unsafe
|   |   |   return ms_strings_libc.memcmp(data(text), data(prefix), len(prefix)->usize) == 0
|
|   [i1]endsWith(string: text, string: suffix) @pure
|   |   i32 start = len(text) - len(suffix)
|   |   if start < 0: return false
|   |   unsafe
|   |   |   return ms_strings_libc.memcmp(ptrAdd(data(text), start), data(suffix), len(suffix)->usize) == 0
|
|   // Non-overlapping matches; an empty part matches between every byte, len(text) + 1 times
|   [i32]count(string: text, string: part) @pure
|   |   if len(part) == 0: return len(text) + 1
|   |   i32 found = 0
|   |   unsafe
|   |   |   ptr<char> at = ms_strings_libc.strstr(data(text), data(part))
|   |   |   while !ptrNull(at)
|   |   |   |   found += 1
|   |   |   |   at = ms_strings_libc.strstr(ptrAdd(at, len(part)), data(part))
|   |   return found
|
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
|   [i1]isSpace(string: text) @pure
|   |   for c in text
|   |   |   if c != ' ' and c != '\t' and c != '\n' and c != '\r'
|   |   |   |   return false
|   |   return true
|
|   [string]trim(string: text) @pure
|   |   i32 start = 0
|   |   i32 end = len(text) - 1
|   |   while start >= 0 and start <= end and end < len(text) and (text[start] == ' ' or text[start] == '\t' or text[start] == '\n' or text[start] == '\r')
|   |   |   start += 1
|   |   while end >= start
|   |   |   if end < 0 or end >= len(text): break
|   |   |   char c = text[end]
|   |   |   if c != ' ' and c != '\t' and c != '\n' and c != '\r': break
|   |   |   end -= 1
|   |   return substr(text, start, end - start + 1)
|
|   // Non-overlapping split; an empty separator is a panic
|   [array<string>]split(string: text, string: separator) @pure
|   |   if len(separator) == 0: panic("split: empty delimiter")
|   |   array<string> parts = []
|   |   i32 start = 0
|   |   unsafe
|   |   |   const ptr<char> base = data(text)
|   |   |   ptr<char> at = ms_strings_libc.strstr(base, data(separator))
|   |   |   while !ptrNull(at)
|   |   |   |   const i32 end = (at - base)->i32
|   |   |   |   if len(parts) < 2147483647: push(parts, substr(text, start, end - start))
|   |   |   |   start = end + len(separator)
|   |   |   |   if start < 0 or start > len(text): break
|   |   |   |   at = ms_strings_libc.strstr(ptrAdd(data(text), start), data(separator))
|   |   if len(parts) < 2147483647: push(parts, substr(text, start, len(text) - start))
|   |   return parts
|
|   // Reverses bytes, so it can break UTF-8
|   [string]reverse(string: text) @pure
|   |   const i32 n = len(text)
|   |   array<char> chars = make<char>(n)
|   |   for i in range(0, n)
|   |   |   chars[i] = text[n - i - 1]
|   |   return cstr(chars)
|
|   [string]lower(string: text) @pure
|   |   string result = ""
|   |   for c in text
|   |   |   if c >= 'A' and c <= 'Z'
|   |   |   |   result += (c->i32 + 32)->char
|   |   |   else
|   |   |   |   result += c
|   |   return result
|
|   [string]upper(string: text) @pure
|   |   string result = ""
|   |   for c in text
|   |   |   if c >= 'a' and c <= 'z'
|   |   |   |   result += (c->i32 - 32)->char
|   |   |   else
|   |   |   |   result += c
|   |   return result
|
|   [array<char>]toArray(string: text) @pure
|   |   const i32 n = len(text)
|   |   array<char> result = make<char>(n)
|   |   if n == 0: return result
|   |   unsafe
|   |   |   ms_strings_libc.memcpy(data(result), data(text), n->usize)
|   |   return result
