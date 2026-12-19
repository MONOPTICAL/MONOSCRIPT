// Вне namespace короткое имя вызывает нативную функцию без рекурсии.
[string]ms_strings_substr(string: text, i32: start, i32: length) @private @pure
|   return substr(text, start, length)

[i1]ms_strings_startsWith(string: text, string: prefix) @private @pure
|   return startsWith(text, prefix)

[i1]ms_strings_endsWith(string: text, string: suffix) @private @pure
|   return endsWith(text, suffix)

[i32]ms_strings_count(string: text, string: part) @private @pure
|   return count(text, part)

[i1]ms_strings_isNumeric(string: text) @private @pure
|   return isNumeric(text)
 
[i1]ms_strings_isSpace(string: text) @private @pure
|   return isSpace(text)

[array<string>]ms_strings_split(string: text, string: separator) @private @pure
|   return split(text, separator)

[string]ms_strings_reverse(string: text) @private @pure
|   return reverse(text)

[string]ms_strings_lower(string: text) @private @pure
|   return lower(text)

[string]ms_strings_upper(string: text) @private @pure
|   return upper(text)

[array<char>]ms_strings_toArray(string: text) @private @pure
|   return toArray(text)

[namespace]strings
|   [string]concat(string: lhs, string: rhs) @pure
|   |   return scat(lhs, rhs)
|
|   [string]substr(string: text, i32: start, i32: length) @pure
|   |   return ms_strings_substr(text, start, length)
|
|   [i32]indexOf(string: text, string: needle) @pure
|   |   return strfind(text, needle)
|
|   [i1]startsWith(string: text, string: prefix) @pure
|   |   if len(text) < len(prefix)
|   |   |   return false
|   |   
|   |   for i in range(len(prefix))
|   |   |   if text[i] != prefix[i]
|   |   |   |   return false
|   |   return true
|
|   [i1]endsWith(string: text, string: suffix) @pure
|   |   if len(text) < len(suffix)
|   |   |   return false
|   |   for i in range(len(suffix))
|   |   |   if text[len(text) - len(suffix) + i] != suffix[i]
|   |   |   |   return false
|   |   return true
|
|   [i32]count(string: text, string: part) @pure
|   |   return ms_strings_count(text, part)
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
|   |   return strim(text)
|
|   [array<string>]split(string: text, string: separator) @pure
|   |   return ms_strings_split(text, separator)
|
|   [string]reverse(string: text) @pure
|   |   return ms_strings_reverse(text)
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
|   |   return ms_strings_toArray(text)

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
|   |   for c in text
|   |   |   push(self.buffer, c)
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
