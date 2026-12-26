// JSON: дерево json.Value, json.parse и json.stringify

// JSON: json.parse gives a tree of json.Value, json.stringify and json.pretty write it. Lines and Writer work in parts
[namespace]json
|   // The kind of a value: json.Kind.Int outside this namespace
|   [enum]Kind
|   |   Null
|   |   Bool
|   |   Int
|   |   Float
|   |   String
|   |   Array
|   |   Object
|
|   // One JSON value. A whole number without a point and an exponent that fits in i64 is in integer (Int),
|   // other numbers are in number (Float). An object has its keys in keys and the values in items under the same index,
|   // the order of the fields is kept
|   [struct]Value
|   |   Kind kind = Kind.Null
|   |   i1 boolean = false
|   |   i64 integer = 0
|   |   f64 number = 0.0
|   |   string text = ""
|   |   array<Value> items = []
|   |   array<string> keys = []
|   |
|   |   // The kind as a word for messages: "null", "bool", "integer", "number", "string", "array" or "object"
|   |   [string]typeName() @pure
|   |   |   if self.kind == Kind.Null: return "null"
|   |   |   if self.kind == Kind.Bool: return "bool"
|   |   |   if self.kind == Kind.Int: return "integer"
|   |   |   if self.kind == Kind.Float: return "number"
|   |   |   if self.kind == Kind.String: return "string"
|   |   |   if self.kind == Kind.Array: return "array"
|   |   |   return "object"
|   |
|   |   // Whether this is null
|   |   [i1]isNull() @pure
|   |   |   return self.kind == Kind.Null
|   |
|   |   // The number of elements of an array or fields of an object, 0 for other values
|   |   [i32]len() @pure
|   |   |   if self.kind == Kind.Array or self.kind == Kind.Object: return len(self.items)
|   |   |   return 0
|   |
|   |   // The index of a field of an object, or -1. The search goes through all keys
|   |   [i32]keyIndex(string: key) @pure
|   |   |   ensures result >= -1 and result < len(self.keys)
|   |   |   for i in range(len(self.keys))
|   |   |   |   if self.keys[i] == key: return i
|   |   |   return -1
|   |
|   |   // Whether this is an object with such a key
|   |   [i1]hasKey(string: key) @pure
|   |   |   return self.kind == Kind.Object and self.keyIndex(key) >= 0
|   |
|   |   // keys и items открыты, и руками их можно сделать разной длины. Ключу без значения достаётся null,
|   |   // значение без ключа пропадает
|   |   [void]align() @private
|   |   |   ensures len(self.items) == len(self.keys) and len(self.keys) == old(len(self.keys))
|   |   |   if len(self.items) != len(self.keys): resize(self.items, len(self.keys))
|   |
|   |   // A field of an object. Error code 1: not an object, 2: no such key, 3: the key has no value because items was changed by hand
|   |   [result<Value>]get(string: key)
|   |   |   if self.kind != Kind.Object: return err(1, "json: expected object, got " + self.typeName())
|   |   |   i32 i = self.keyIndex(key)
|   |   |   if i < 0: return err(2, "json: no key '" + key + "'")
|   |   |   if i >= len(self.items): return err(3, "json: key '" + key + "' has no value")
|   |   |   return ok(self.items[i])
|   |
|   |   // An element of an array. Error code 1: not an array, 2: the index is outside the array
|   |   [result<Value>]at(i32: index)
|   |   |   if self.kind != Kind.Array: return err(1, "json: expected array, got " + self.typeName())
|   |   |   if index < 0 or index >= len(self.items): return err(2, "json: index " + index + " out of range (len " + len(self.items) + ")")
|   |   |   return ok(self.items[index])
|   |
|   |   // The text of a string. Another kind is an error
|   |   [result<string>]asString()
|   |   |   if self.kind != Kind.String: return err(1, "json: expected string, got " + self.typeName())
|   |   |   return ok(self.text)
|   |
|   |   // The value of true or false. Another kind is an error
|   |   [result<i1>]asBool()
|   |   |   if self.kind != Kind.Bool: return err(1, "json: expected bool, got " + self.typeName())
|   |   |   return ok(self.boolean)
|   |
|   |   // A whole number. 3.0 and 1e3 fit too if they are within i64. Another kind is an error
|   |   [result<i64>]asInt()
|   |   |   if self.kind == Kind.Int: return ok(self.integer)
|   |   |   if self.kind == Kind.Float
|   |   |   |   f64 x = self.number
|   |   |   |   if x == ms_math_trunc(x) and x >= -9223372036854775808.0 and x < 9223372036854775808.0
|   |   |   |   |   return ok(x->i64)
|   |   |   |   return err(1, "json: expected integer, got " + cstr(x))
|   |   |   return err(1, "json: expected integer, got " + self.typeName())
|   |
|   |   // Any number. A large integer loses precision above 2^53. Another kind is an error
|   |   [result<f64>]asFloat()
|   |   |   if self.kind == Kind.Float: return ok(self.number)
|   |   |   if self.kind == Kind.Int: return ok(self.integer->f64)
|   |   |   return err(1, "json: expected number, got " + self.typeName())
|   |
|   |   // Sets a field of an object: replaces the value of the key or adds the key at the end. Anything but an object panics
|   |   [void]put(string: key, Value: value)
|   |   |   ensures len(self.keys) <= old(len(self.keys)) + 1
|   |   |   if self.kind != Kind.Object
|   |   |   |   panic("json: put on " + self.typeName())
|   |   |   if len(self.keys) >= 2147483647: panic("json: object is too large")
|   |   |   self.align()
|   |   |   i32 i = self.keyIndex(key)
|   |   |   if i >= 0
|   |   |   |   self.items[i] = value
|   |   |   else
|   |   |   |   push(self.keys, key)
|   |   |   |   push(self.items, value)
|   |
|   |   // Adds an element to the end of an array. Anything but an array panics
|   |   [void]add(Value: value)
|   |   |   ensures len(self.items) == old(len(self.items)) + 1
|   |   |   if self.kind != Kind.Array
|   |   |   |   panic("json: add on " + self.typeName())
|   |   |   if len(self.items) >= 2147483647: panic("json: array is too large")
|   |   |   push(self.items, value)
|   |
|   |   // Removes a field of an object. An absent key changes nothing. Anything but an object panics
|   |   [void]removeKey(string: key)
|   |   |   ensures len(self.keys) <= old(len(self.keys))
|   |   |   if self.kind != Kind.Object
|   |   |   |   panic("json: removeKey on " + self.typeName())
|   |   |   i32 i = self.keyIndex(key)
|   |   |   if i < 0: return null
|   |   |   self.align()
|   |   |   for j in range(i, len(self.keys) - 1)
|   |   |   |   self.keys[j] = self.keys[j + 1]
|   |   |   |   self.items[j] = self.items[j + 1]
|   |   |   pop(self.keys)
|   |   |   pop(self.items)
|
|   // The state of parsing: the text, the position in bytes and the nesting limit. For json.parse itself
|   [struct]Reader
|   |   string source = ""
|   |   i64 firstLine = 1
|   |   i32 pos = 0
|   |   i32 maxDepth = 512
|
|   // A new null
|   [Value]nullValue()
|   |   return Value()
|
|   // A new true or false
|   [Value]boolValue(i1: x)
|   |   Value v = Value()
|   |   v.kind = Kind.Bool
|   |   v.boolean = x
|   |   return v
|
|   // A new whole number
|   [Value]intValue(i64: x)
|   |   Value v = Value()
|   |   v.kind = Kind.Int
|   |   v.integer = x
|   |   return v
|
|   // A new number with a fraction. nan and infinity are written as null
|   [Value]floatValue(f64: x)
|   |   Value v = Value()
|   |   v.kind = Kind.Float
|   |   v.number = x
|   |   return v
|
|   // A new string
|   [Value]stringValue(string: x)
|   |   Value v = Value()
|   |   v.kind = Kind.String
|   |   v.text = x
|   |   return v
|
|   // A new empty array, fill it with add
|   [Value]arrayValue()
|   |   ensures result.kind == Kind.Array and len(result.items) == 0
|   |   Value v = Value()
|   |   v.kind = Kind.Array
|   |   return v
|
|   // A new empty object, fill it with put
|   [Value]objectValue()
|   |   ensures result.kind == Kind.Object and len(result.keys) == 0
|   |   Value v = Value()
|   |   v.kind = Kind.Object
|   |   return v
|
|   // ---------- Разбор ----------
|
|   // Parses the whole text as one value. Error code 1: syntax, 2: nesting deeper than 512,
|   // 3: a number outside f64. The message starts with "json: line L, column C:", the column counts bytes
|   [result<Value>]parse(string: source)
|   |   return parseWith(source, 512)
|
|   // parse with another nesting limit
|   [result<Value>]parseWith(string: source, i32: maxDepth)
|   |   return parseAt(source, maxDepth, 1)
|
|   // firstLine это номер первой строки source для сообщений об ошибках
|   [result<Value>]parseAt(string: source, i32: maxDepth, i64: firstLine) @private
|   |   Reader r = Reader()
|   |   r.firstLine = firstLine
|   |   r.source = source
|   |   r.maxDepth = maxDepth
|   |   skipSpace(r)
|   |   Value value = readValue(r, 0)?
|   |   skipSpace(r)
|   |   if r.pos < len(source): return err(1, where(r) + "unexpected " + describe(r) + " after the value")
|   |   return ok(value)
|
|   // "json: line L, column C: " для текущей позиции
|   [string]where(Reader: r) @private
|   |   i64 line = r.firstLine
|   |   i32 lineStart = 0
|   |   for i in range(r.pos)
|   |   |   if i >= len(r.source): break
|   |   |   if r.source[i]->i32 == 10
|   |   |   |   line = line + 1
|   |   |   |   lineStart = i + 1
|   |   return "json: line " + line + ", column " + (r.pos - lineStart + 1) + ": "
|
|   [string]describe(Reader: r) @private
|   |   if r.pos < 0 or r.pos >= len(r.source): return "end of input"
|   |   i32 c = r.source[r.pos]->i32
|   |   if c >= 33 and c <= 126: return "'" + r.source[r.pos] + "'"
|   |   return "byte " + c
|
|   [void]skipSpace(Reader: r) @private
|   |   while r.pos >= 0 and r.pos < len(r.source)
|   |   |   i32 c = r.source[r.pos]->i32
|   |   |   if c != 32 and c != 9 and c != 10 and c != 13: return null
|   |   |   r.pos = r.pos + 1
|
|   [i1]peekIs(Reader: r, char: c) @private
|   |   return r.pos >= 0 and r.pos < len(r.source) and r.source[r.pos] == c
|
|   [i1]digitAt(Reader: r) @private
|   |   return r.pos >= 0 and r.pos < len(r.source) and r.source[r.pos] >= '0' and r.source[r.pos] <= '9'
|
|   [result<Value>]readValue(Reader: r, i32: depth) @private
|   |   if r.pos < 0 or r.pos >= len(r.source): return err(1, where(r) + "unexpected end of input, expected a value")
|   |   char c = r.source[r.pos]
|   |   if c == '{': return readObject(r, depth + 1)
|   |   if c == '[': return readArray(r, depth + 1)
|   |   if c->i32 == 34
|   |   |   string s = readString(r)?
|   |   |   return ok(stringValue(s))
|   |   if c == 't': return readWord(r, "true", boolValue(true))
|   |   if c == 'f': return readWord(r, "false", boolValue(false))
|   |   if c == 'n': return readWord(r, "null", nullValue())
|   |   if c == '-' or (c >= '0' and c <= '9'): return readNumber(r)
|   |   return err(1, where(r) + "unexpected " + describe(r) + ", expected a value")
|
|   [result<Value>]readWord(Reader: r, string: word, Value: value) @private
|   |   if r.pos + len(word) > len(r.source) or substr(r.source, r.pos, len(word)) != word
|   |   |   return err(1, where(r) + "unexpected " + describe(r) + ", expected " + word)
|   |   r.pos = r.pos + len(word)
|   |   return ok(value)
|
|   [result<Value>]readObject(Reader: r, i32: depth) @private
|   |   if depth > r.maxDepth: return err(2, where(r) + "nesting is deeper than " + r.maxDepth)
|   |   r.pos = r.pos + 1
|   |   Value object = objectValue()
|   |   map<string, i32> index = {}
|   |   skipSpace(r)
|   |   if peekIs(r, '}')
|   |   |   r.pos = r.pos + 1
|   |   |   return ok(object)
|   |   while true
|   |   |   skipSpace(r)
|   |   |   if r.pos < 0 or r.pos >= len(r.source) or r.source[r.pos]->i32 != 34
|   |   |   |   return err(1, where(r) + "unexpected " + describe(r) + ", expected a string key")
|   |   |   string key = readString(r)?
|   |   |   skipSpace(r)
|   |   |   if !peekIs(r, ':'): return err(1, where(r) + "unexpected " + describe(r) + ", expected ':' after the key")
|   |   |   r.pos = r.pos + 1
|   |   |   skipSpace(r)
|   |   |   Value value = readValue(r, depth)?
|   |   |   // Повтор ключа: побеждает последнее значение, как в JavaScript
|   |   |   if has(index, key)
|   |   |   |   i32 slot = index[key]
|   |   |   |   if slot >= 0 and slot < len(object.items): object.items[slot] = value
|   |   |   else
|   |   |   |   if len(object.keys) >= 2147483647: return err(1, where(r) + "object is too large")
|   |   |   |   if len(object.items) >= 2147483647: return err(1, where(r) + "object is too large")
|   |   |   |   index[key] = len(object.keys)
|   |   |   |   appendPart(object.keys, key)
|   |   |   |   appendValue(object.items, value)
|   |   |   skipSpace(r)
|   |   |   if peekIs(r, '}')
|   |   |   |   r.pos = r.pos + 1
|   |   |   |   return ok(object)
|   |   |   if !peekIs(r, ','): return err(1, where(r) + "unexpected " + describe(r) + ", expected ',' or '}'")
|   |   |   r.pos = r.pos + 1
|   |   return err(1, where(r) + "object is not closed")
|
|   [result<Value>]readArray(Reader: r, i32: depth) @private
|   |   if depth > r.maxDepth: return err(2, where(r) + "nesting is deeper than " + r.maxDepth)
|   |   r.pos = r.pos + 1
|   |   Value list = arrayValue()
|   |   skipSpace(r)
|   |   if peekIs(r, ']')
|   |   |   r.pos = r.pos + 1
|   |   |   return ok(list)
|   |   while true
|   |   |   skipSpace(r)
|   |   |   Value value = readValue(r, depth)?
|   |   |   if len(list.items) >= 2147483647: return err(1, where(r) + "array is too large")
|   |   |   push(list.items, value)
|   |   |   skipSpace(r)
|   |   |   if peekIs(r, ']')
|   |   |   |   r.pos = r.pos + 1
|   |   |   |   return ok(list)
|   |   |   if !peekIs(r, ','): return err(1, where(r) + "unexpected " + describe(r) + ", expected ',' or ']'")
|   |   |   r.pos = r.pos + 1
|   |   return err(1, where(r) + "array is not closed")
|
|   // Строка в кавычках. Куски без экранирования копируются целиком, склейка в конце
|   [result<string>]readString(Reader: r) @private
|   |   i32 opening = r.pos
|   |   r.pos = r.pos + 1
|   |   array<string> parts = []
|   |   i32 start = r.pos
|   |   while r.pos >= 0 and r.pos < len(r.source)
|   |   |   i32 c = r.source[r.pos]->i32
|   |   |   if c == 34
|   |   |   |   if r.pos > start: appendPart(parts, substr(r.source, start, r.pos - start))
|   |   |   |   r.pos = r.pos + 1
|   |   |   |   return ok(joinRange(parts, "", 0, len(parts)))
|   |   |   if c == 92
|   |   |   |   if r.pos > start: appendPart(parts, substr(r.source, start, r.pos - start))
|   |   |   |   string piece = readEscape(r)?
|   |   |   |   appendPart(parts, piece)
|   |   |   |   start = r.pos
|   |   |   else if c < 32
|   |   |   |   return err(1, where(r) + "control character " + c + " inside a string, write it as an escape")
|   |   |   else
|   |   |   |   r.pos = r.pos + 1
|   |   r.pos = opening
|   |   return err(1, where(r) + "string is not closed")
|
|   [i32]hexValue(char: c) @private
|   |   if c >= '0' and c <= '9': return c->i32 - 48
|   |   if c >= 'a' and c <= 'f': return c->i32 - 87
|   |   if c >= 'A' and c <= 'F': return c->i32 - 55
|   |   return -1
|
|   // Четыре hex-цифры после \u; r.pos стоит на u
|   [result<i32>]readHex4(Reader: r) @private
|   |   if r.pos < 0 or r.pos > len(r.source) - 5: return err(1, where(r) + "expected 4 hex digits after \\u")
|   |   i32 code = 0
|   |   for i in range(1, 5)
|   |   |   i32 digit = hexValue(r.source[r.pos + i])
|   |   |   if digit < 0: return err(1, where(r) + "expected 4 hex digits after \\u")
|   |   |   code = code * 16 + digit
|   |   r.pos = r.pos + 5
|   |   return ok(code)
|
|   // Экранирование; r.pos стоит на обратной косой черте
|   [result<string>]readEscape(Reader: r) @private
|   |   if r.pos < 0 or r.pos >= len(r.source) - 1: return err(1, where(r) + "string is not closed")
|   |   r.pos = r.pos + 1
|   |   char e = r.source[r.pos]
|   |   i32 code = e->i32
|   |   if code == 34 or code == 92 or e == '/'
|   |   |   r.pos = r.pos + 1
|   |   |   return ok("" + e)
|   |   if e == 'n': code = 10
|   |   else if e == 't': code = 9
|   |   else if e == 'r': code = 13
|   |   else if e == 'b': code = 8
|   |   else if e == 'f': code = 12
|   |   else if e == 'u'
|   |   |   r.pos = r.pos - 1
|   |   |   i32 at = r.pos
|   |   |   r.pos = r.pos + 1
|   |   |   i32 cp = readHex4(r)?
|   |   |   if cp >= 56320 and cp <= 57343
|   |   |   |   r.pos = at
|   |   |   |   return err(1, where(r) + "lone low surrogate \\u" + hex4(cp))
|   |   |   if cp >= 55296 and cp <= 56319
|   |   |   |   if r.pos < 0 or r.pos >= len(r.source) - 1 or r.source[r.pos]->i32 != 92 or r.source[r.pos + 1] != 'u'
|   |   |   |   |   r.pos = at
|   |   |   |   |   return err(1, where(r) + "high surrogate \\u" + hex4(cp) + " must be followed by a low one")
|   |   |   |   r.pos = r.pos + 1
|   |   |   |   i32 low = readHex4(r)?
|   |   |   |   if low < 56320 or low > 57343
|   |   |   |   |   r.pos = at
|   |   |   |   |   return err(1, where(r) + "high surrogate \\u" + hex4(cp) + " must be followed by a low one")
|   |   |   |   cp = 65536 + (cp - 55296) * 1024 + (low - 56320)
|   |   |   if cp == 0
|   |   |   |   r.pos = at
|   |   |   |   return err(1, where(r) + "\\u0000 is not supported: strings cannot hold a NUL byte")
|   |   |   return ok(utf8(cp))
|   |   else
|   |   |   r.pos = r.pos - 1
|   |   |   return err(1, where(r) + "unknown escape \\" + e)
|   |   r.pos = r.pos + 1
|   |   return ok("" + code->char)
|
|   // Кодовая точка в байты UTF-8
|   [string]utf8(i32: cp) @private
|   |   if cp < 128: return "" + cp->char
|   |   if cp < 2048: return "" + (192 + cp / 64)->char + (128 + cp % 64)->char
|   |   if cp < 65536: return "" + (224 + cp / 4096)->char + (128 + (cp / 64) % 64)->char + (128 + cp % 64)->char
|   |   return "" + (240 + cp / 262144)->char + (128 + (cp / 4096) % 64)->char + (128 + (cp / 64) % 64)->char + (128 + cp % 64)->char
|
|   [string]hex4(i32: code) @private
|   |   string digits = "0123456789abcdef"
|   |   return "" + digits[(code / 4096) band 15] + digits[(code / 256) band 15] + digits[(code / 16) band 15] + digits[code band 15]
|
|   // Целое без точки и экспоненты; ошибка, если не влезает в i64. Цифры уже проверены
|   [result<i64>]parseInt64(string: s) @private
|   |   if len(s) == 0: return err(1, "empty")
|   |   i1 negative = s[0] == '-'
|   |   i32 i = 0
|   |   if negative: i = 1
|   |   i64 acc = 0 // копим отрицательным, чтобы влез и самый маленький i64
|   |   i64 smallest = -9223372036854775807 - 1
|   |   while i >= 0 and i < len(s)
|   |   |   i64 digit = (s[i]->i32 - 48)->i64
|   |   |   if acc < (smallest + digit) / 10: return err(1, "overflow")
|   |   |   acc = acc * 10 - digit
|   |   |   i = i + 1
|   |   if negative: return ok(acc)
|   |   if acc == smallest: return err(1, "overflow")
|   |   return ok(-acc)
|
|   [result<Value>]readNumber(Reader: r) @private
|   |   i32 start = r.pos
|   |   if peekIs(r, '-'): r.pos = r.pos + 1
|   |   if !digitAt(r): return err(1, where(r) + "unexpected " + describe(r) + ", expected a digit")
|   |   if peekIs(r, '0')
|   |   |   r.pos = r.pos + 1
|   |   |   if digitAt(r): return err(1, where(r) + "leading zeros are not allowed")
|   |   else
|   |   |   while digitAt(r)
|   |   |   |   r.pos = r.pos + 1
|   |   i1 isFloat = false
|   |   if peekIs(r, '.')
|   |   |   isFloat = true
|   |   |   r.pos = r.pos + 1
|   |   |   if !digitAt(r): return err(1, where(r) + "unexpected " + describe(r) + ", expected a digit after '.'")
|   |   |   while digitAt(r)
|   |   |   |   r.pos = r.pos + 1
|   |   if peekIs(r, 'e') or peekIs(r, 'E')
|   |   |   isFloat = true
|   |   |   r.pos = r.pos + 1
|   |   |   if peekIs(r, '+') or peekIs(r, '-'): r.pos = r.pos + 1
|   |   |   if !digitAt(r): return err(1, where(r) + "unexpected " + describe(r) + ", expected a digit in the exponent")
|   |   |   while digitAt(r)
|   |   |   |   r.pos = r.pos + 1
|   |   string literal = substr(r.source, start, r.pos - start)
|   |   if !isFloat
|   |   |   result<i64> whole = parseInt64(literal)
|   |   |   if whole.ok: return ok(intValue(whole.value))
|   |   f64 x = ms_parse_f64(literal)
|   |   if x - x != 0.0
|   |   |   r.pos = start
|   |   |   return err(3, where(r) + "number " + literal + " is out of range")
|   |   return ok(floatValue(x))
|
|   // ---------- Запись ----------
|
|   // Compact JSON without spaces. nan and infinity are written as null, as in JavaScript
|   [string]stringify(Value: value)
|   |   return write(value, "", "")
|
|   // JSON with line breaks and indent spaces for each level
|   [string]pretty(Value: value, i32: indent)
|   |   string unit = ""
|   |   for i in range(indent)
|   |   |   unit = unit + " "
|   |   return write(value, unit, "")
|
|   [string]write(Value: value, string: unit, string: current) @private
|   |   if value.kind == Kind.Null: return "null"
|   |   if value.kind == Kind.Bool
|   |   |   if value.boolean: return "true"
|   |   |   return "false"
|   |   if value.kind == Kind.Int: return cstr(value.integer)
|   |   if value.kind == Kind.Float
|   |   |   if value.number - value.number != 0.0: return "null"
|   |   |   return cstr(value.number)
|   |   if value.kind == Kind.String: return quote(value.text)
|   |   if len(value.items) == 0
|   |   |   if value.kind == Kind.Array: return "[]"
|   |   |   return "{}"
|   |   string inner = current + unit
|   |   array<string> parts = []
|   |   for i in range(len(value.items))
|   |   |   if i >= len(value.items): break
|   |   |   Value child = value.items[i]
|   |   |   string item = ""
|   |   |   if value.kind == Kind.Object
|   |   |   |   if i >= len(value.keys): break
|   |   |   |   item = quote(value.keys[i]) + ":"
|   |   |   |   if len(unit) > 0: item = item + " "
|   |   |   appendPart(parts, item + write(child, unit, inner))
|   |   string open = "["
|   |   string close = "]"
|   |   if value.kind == Kind.Object
|   |   |   open = "{"
|   |   |   close = "}"
|   |   if len(unit) == 0: return open + joinRange(parts, ",", 0, len(parts)) + close
|   |   return open + "\n" + inner + joinRange(parts, ",\n" + inner, 0, len(parts)) + "\n" + current + close
|
|   // A JSON string literal: quotes around the text, with the quote, the backslash and control characters escaped
|   [string]quote(string: s)
|   |   array<string> parts = ["\""]
|   |   i32 start = 0
|   |   for i in range(len(s))
|   |   |   i32 c = s[i]->i32
|   |   |   if c == 34 or c == 92 or c < 32
|   |   |   |   if i > start: appendPart(parts, substr(s, start, i - start))
|   |   |   |   if c == 34: appendPart(parts, "\\\"")
|   |   |   |   else if c == 92: appendPart(parts, "\\\\")
|   |   |   |   else if c == 10: appendPart(parts, "\\n")
|   |   |   |   else if c == 9: appendPart(parts, "\\t")
|   |   |   |   else if c == 13: appendPart(parts, "\\r")
|   |   |   |   else if c == 8: appendPart(parts, "\\b")
|   |   |   |   else if c == 12: appendPart(parts, "\\f")
|   |   |   |   else: appendPart(parts, "\\u" + hex4(c))
|   |   |   |   start = i + 1
|   |   if len(s) > start: appendPart(parts, substr(s, start, len(s) - start))
|   |   appendPart(parts, "\"")
|   |   return joinRange(parts, "", 0, len(parts))
|
|   [void]appendPart(array<string>: parts, string: piece) @private
|   |   if len(parts) < 2147483647: push(parts, piece)

|   [void]appendValue(array<Value>: items, Value: value) @private
|   |   if len(items) < 2147483647: push(items, value)
|
|   // Склейка parts[lo, hi) через sep пополам: O(n log n) вместо O(n^2) у склейки по одному
|   [string]joinRange(array<string>: parts, string: sep, i32: lo, i32: hi) @pure @private
|   |   if lo < 0 or hi > len(parts) or hi <= lo: return ""
|   |   if hi - lo == 1: return parts[lo]
|   |   i32 mid = lo + (hi - lo) / 2
|   |   return joinRange(parts, sep, lo, mid) + sep + joinRange(parts, sep, mid, hi)
|
|   // ---------- JSON Lines: по одному значению на строке ----------
|
|   // A value on one line with a line break after it: a ready record of JSON Lines for a file, a socket or an answer
|   [string]line(Value: value)
|   |   return stringify(value) + "\n"
|
|   // All records of a JSON Lines text at once. The first error stops parsing
|   [result<array<Value>>]parseLines(string: text)
|   |   Lines all = Lines()
|   |   all.maxRecord = 2147483647
|   |   all.write(text)
|   |   all.finish()
|   |   array<Value> values = []
|   |   while all.next()?
|   |   |   appendValue(values, all.value)
|   |   return ok(values)
|
|   // Records of JSON Lines from text that comes in parts, cut anywhere:
|   // lines.write(part), then while lines.next()?: use lines.value. After the last part lines.finish() and the same loop again.
|   // Error codes: 1-3 as in parse, 4 is a line longer than maxRecord. A bad line is skipped, and next can be called again
|   [struct]Lines
|   |   i32 maxRecord = 1048576   // байт в одной строке
|   |   i32 maxDepth = 512
|   |   Value value = Value()     // что нашёл последний next
|   |   i64 line = 0              // номер строки этого значения или ошибки, счёт от 1
|   |   string input = "" @private
|   |   i32 at = 0 @private
|   |   i1 ended = false @private
|   |   i1 skipping = false @private
|   |   array<char> pending = [] @private // начало строки, конец которой ещё не пришёл
|   |
|   |   // Adds the next part of the text. Take the ready records with next before the next write, so that they do not pile up
|   |   [void]write(string: part)
|   |   |   if self.at >= 0 and self.at < len(self.input): self.input = substr(self.input, self.at, len(self.input) - self.at) + part
|   |   |   else: self.input = part
|   |   |   self.at = 0
|   |
|   |   // No more text: the last line may have no line break
|   |   [void]finish()
|   |   |   self.ended = true
|   |
|   |   // true: value holds the next record. false: more text is needed, or after finish there are no more records
|   |   [result<i1>]next()
|   |   |   while self.at >= 0 and self.at < len(self.input)
|   |   |   |   char c = self.input[self.at]
|   |   |   |   self.at += 1
|   |   |   |   if c == '\n'
|   |   |   |   |   self.line += 1
|   |   |   |   |   if self.skipping: self.skipping = false
|   |   |   |   |   else if self.take()?: return ok(true)
|   |   |   |   else if !self.skipping
|   |   |   |   |   if len(self.pending) >= self.maxRecord or len(self.pending) >= 2147483647
|   |   |   |   |   |   // Номер строки вырастет на её переносе, а сообщению он нужен уже сейчас
|   |   |   |   |   |   self.skipping = true
|   |   |   |   |   |   resize(self.pending, 0)
|   |   |   |   |   |   return err(4, "json: line " + (self.line + 1) + ", column " + (self.maxRecord->i64 + 1) + ": the record is longer than " + self.maxRecord + " bytes")
|   |   |   |   |   push(self.pending, c)
|   |   |   if !self.ended or len(self.pending) == 0: return ok(false)
|   |   |   self.line += 1
|   |   |   return self.take()
|   |
|   |   // Разбирает накопленную строку. false: в ней одни пробелы
|   |   [result<i1>]take() @private
|   |   |   string text = cstr(self.pending)
|   |   |   resize(self.pending, 0)
|   |   |   i1 blank = true
|   |   |   for c in text
|   |   |   |   if c != ' ' and c != '\t' and c != '\r': blank = false
|   |   |   if blank: return ok(false)
|   |   |   self.value = json.parseAt(text, self.maxDepth, self.line)?
|   |   |   return ok(true)
|
|   // ---------- Запись по частям ----------
|
|   // Writes one document without keeping its tree in memory: beginArray(), any number of value(...), end().
|   // take() gives the ready part of the text, which can be sent at once. A wrong order of calls panics
|   [struct]Writer
|   |   i32 maxDepth = 512
|   |   array<string> out = [] @private
|   |   array<i1> objects = [] @private  // открытые скобки: true это объект
|   |   i1 filled = false @private       // в текущих скобках уже что-то есть, нужна запятая
|   |   i1 named = false @private        // ключ записан и ждёт значение
|   |   i1 started = false @private
|   |
|   |   // Opens an object. Then call key and a value for each field, and end
|   |   [void]beginObject()
|   |   |   if len(self.objects) >= self.maxDepth: panic("json.Writer: nesting is deeper than " + self.maxDepth)
|   |   |   if !self.fits(): panic("json.Writer: a value does not fit here: the document is complete or a key is missing")
|   |   |   self.open(true)
|   |
|   |   // Opens an array. Then write its values, and end
|   |   [void]beginArray()
|   |   |   if len(self.objects) >= self.maxDepth: panic("json.Writer: nesting is deeper than " + self.maxDepth)
|   |   |   if !self.fits(): panic("json.Writer: a value does not fit here: the document is complete or a key is missing")
|   |   |   self.open(false)
|   |
|   |   // Closes the last open array or object
|   |   [void]end()
|   |   |   if len(self.objects) == 0: panic("json.Writer: nothing to end")
|   |   |   if self.named: panic("json.Writer: the key has no value")
|   |   |   if pop(self.objects): self.text("}")
|   |   |   else: self.text("]")
|   |   |   self.filled = true
|   |
|   |   // The key of the next value. Repeated keys are not checked
|   |   [void]key(string: name)
|   |   |   if !self.inObject() or self.named: panic("json.Writer: a key does not fit here")
|   |   |   if self.filled: self.text(",")
|   |   |   self.text(json.quote(name) + ":")
|   |   |   self.named = true
|   |
|   |   // Writes a whole value: an element, the value of a key or the document itself
|   |   [void]value(Value: item)
|   |   |   if !self.fits(): panic("json.Writer: a value does not fit here: the document is complete or a key is missing")
|   |   |   self.before()
|   |   |   self.text(json.stringify(item))
|   |   |   self.filled = true
|   |
|   |   // The text written since the last take
|   |   [string]take()
|   |   |   string text = json.joinRange(self.out, "", 0, len(self.out))
|   |   |   self.out = []
|   |   |   return text
|   |
|   |   // Whether the document is complete: every bracket is closed
|   |   [i1]isDone() @pure
|   |   |   return self.started and len(self.objects) == 0
|   |
|   |   [i1]inObject() @pure @private
|   |   |   i32 last = len(self.objects) - 1
|   |   |   if last < 0 or last >= len(self.objects): return false
|   |   |   return self.objects[last]
|   |
|   |   [void]open(i1: object) @private
|   |   |   self.before()
|   |   |   if len(self.objects) < 2147483647: push(self.objects, object)
|   |   |   if object: self.text("{")
|   |   |   else: self.text("[")
|   |   |   self.filled = false
|   |
|   |   // Значению здесь место: в объекте после ключа, в массиве всегда, снаружи один раз
|   |   [i1]fits() @pure @private
|   |   |   if len(self.objects) == 0: return !self.started
|   |   |   return self.named or !self.inObject()
|   |
|   |   // Запятая перед значением. После ключа её уже поставил key
|   |   [void]before() @private
|   |   |   if self.filled and !self.named: self.text(",")
|   |   |   self.named = false
|   |   |   self.started = true
|   |
|   |   [void]text(string: piece) @private
|   |   |   if len(self.out) < 2147483647: push(self.out, piece)
