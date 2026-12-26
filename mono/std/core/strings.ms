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
|   |   ensures len(self.buffer) == len(text)
|   |   resize(self.buffer, 0)
|   |   self.append(text)
|
|   // Строка не длиннее 2147483647 байт: влезет ли ещё n. Когда длина заранее не известна, спроси до append
|   [i1]fits(i32: n) @pure
|   |   return n >= 0 and n <= 2147483647 - len(self.buffer)
|
|   [void]append(string: text)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + len(text)
|   |   if len(text) > 2147483647 - len(self.buffer): panic("StringBuilder: string too long")
|   |   i32 start = len(self.buffer)
|   |   if len(text) == 0: return
|   |   resize(self.buffer, start + len(text))
|   |   copyInto(self.buffer, start, text)
|
|   [void]append(char: c)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + 1
|   |   push(self.buffer, c)
|
|   [void]append(array<char>: chars)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + old(len(chars))
|   |   if len(chars) > 2147483647 - len(self.buffer): panic("StringBuilder: string too long")
|   |   i32 start = len(self.buffer)
|   |   i32 count = len(chars)
|   |   resize(self.buffer, start + count)
|   |   // Сохраняем исходную длину и при добавлении собственного буфера.
|   |   if count <= len(chars): copyInto(self.buffer, start, chars, 0, count)
|
|   [void]appendChar(char: c)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + 1
|   |   push(self.buffer, c)
|
|   [void]appendLine()
|   |   ensures len(self.buffer) == old(len(self.buffer)) + 1
|   |   push(self.buffer, '\n')
|
|   [void]appendLine(string: text)
|   |   ensures len(self.buffer) == old(len(self.buffer)) + len(text) + 1
|   |   if len(text) >= 2147483647 - len(self.buffer): panic("StringBuilder: string too long")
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
|   |   ensures len(self.buffer) == 0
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
|   [i32]indexOf(string: text, string: needle) @pure
|   |   ensures result >= -1 and result <= len(text)
|   |   return findFrom(text, needle, 0)
|
|   [i1]startsWith(string: text, string: prefix) @pure
|   |   return matched(text, prefix, 0) == len(prefix)
|
|   [i1]endsWith(string: text, string: suffix) @pure
|   |   if len(suffix) > len(text): return false
|   |   return matched(text, suffix, len(text) - len(suffix)) == len(suffix)
|
|   [i32]count(string: text, string: part) @pure
|   |   if len(part) == 0: return len(text) + 1
|   |   i32 found = 0
|   |   i32 at = findFrom(text, part, 0)
|   |   while at >= 0
|   |   |   found += 1
|   |   |   at = findFrom(text, part, at + len(part))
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
|   // Обратное к split. Время O(n log k) для k частей, а не квадрат, как у += в цикле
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
|   [string]reverse(string: text) @pure
|   |   ensures len(result) == len(text)
|   |   const i32 n = len(text)
|   |   array<char> chars = make<char>(n)
|   |   for i in range(0, n)
|   |   |   chars[i] = text[n - i - 1]
|   |   return cstr(chars)
|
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
|   [array<char>]toArray(string: text) @pure
|   |   ensures len(result) == len(text)
|   |   const i32 n = len(text)
|   |   array<char> result = make<char>(n)
|   |   copyInto(result, 0, text)
|   |   return result
