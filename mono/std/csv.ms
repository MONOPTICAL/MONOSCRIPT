// CSV by RFC 4180: a field in quotes can hold separators, line breaks and doubled quotes.
// Lines end with \n, \r\n or \r. Empty lines and a byte order mark at the start are skipped.
// The first record is not special: whether it is a header is up to you
use mono.core.strings

// CSV by RFC 4180: csv.parse and csv.line for whole texts, csv.Reader for text that comes in parts
[namespace]csv
|   // The whole text at once. A record is an array of fields, and records can have different lengths
|   [result<array<array<string>>>]parse(string: text)
|   |   return parseWith(text, ',')
|
|   // parse with another separator, for example ';' or '\t'
|   [result<array<array<string>>>]parseWith(string: text, char: separator)
|   |   Reader r = Reader()
|   |   r.separator = separator
|   |   r.maxRecord = 2147483647
|   |   r.write(text)
|   |   r.finish()
|   |   array<array<string>> records = []
|   |   while r.next()?
|   |   |   if len(records) < 2147483647: push(records, r.record)
|   |   return ok(records)
|
|   // Where the reader stands inside a record. For the reader itself
|   [enum]State
|   |   Start    // before the first byte of a field
|   |   Plain
|   |   Quoted
|   |   Quote    // after a quote inside a quoted field: the end of the field or the first half of a doubled quote
|
|   // Reads records from text that comes in parts, cut anywhere:
|   // r.write(part), then while r.next()?: use r.record. After the last part r.finish() and the same loop again.
|   // Error codes: 1 is wrong quotes, 2 is a record over maxRecord. After an error nothing more can be read
|   [struct]Reader
|   |   char separator = ','
|   |   i32 maxRecord = 1048576       // bytes of one record without its quotes
|   |   array<string> record = []     // what the last next found
|   |   i64 line = 1                  // where reading stands, and after an error the place of the error
|   |   i64 column = 1                // in bytes
|   |   string input = "" @private
|   |   i32 at = 0 @private
|   |   i1 ended = false @private
|   |   State state = State.Start @private
|   |   array<char> field = [] @private
|   |   array<string> fields = [] @private
|   |   i32 size = 0 @private
|   |   i32 mark = 0 @private         // bytes of the byte order mark seen so far
|   |   i1 afterReturn = false @private
|   |   i64 quoteLine = 0 @private
|   |   i64 quoteColumn = 0 @private
|   |   string problem = "" @private
|   |   i32 problemCode = 0 @private
|   |
|   |   // Adds the next part of the text. Take the ready records with next before the next write, so that they do not pile up
|   |   [void]write(string: part)
|   |   |   if self.at >= len(self.input): self.input = part
|   |   |   else if self.at >= 0: self.input = substr(self.input, self.at, len(self.input) - self.at) + part
|   |   |   self.at = 0
|   |
|   |   // No more text: the last record may have no line break
|   |   [void]finish()
|   |   |   self.ended = true
|   |
|   |   // true: record holds the next one. false: more text is needed, or after finish that was all
|   |   [result<i1>]next()
|   |   |   if self.problemCode != 0: return err(self.problemCode, self.problem)
|   |   |   while self.at >= 0 and self.at < len(self.input)
|   |   |   |   char c = self.input[self.at]
|   |   |   |   if self.skipMark(c)
|   |   |   |   |   self.at += 1
|   |   |   |   |   continue
|   |   |   |   // \r\n is one line break, but inside quotes both bytes belong to the field
|   |   |   |   i1 pair = self.afterReturn and c == '\n'
|   |   |   |   self.afterReturn = false
|   |   |   |   if pair and self.state != State.Quoted
|   |   |   |   |   self.at += 1
|   |   |   |   |   continue
|   |   |   |   i1 done = self.step(c)?
|   |   |   |   self.at += 1
|   |   |   |   self.column += 1
|   |   |   |   if c == '\n' or c == '\r'
|   |   |   |   |   self.afterReturn = c == '\r'
|   |   |   |   |   if !pair: self.line += 1
|   |   |   |   |   self.column = 1
|   |   |   |   if done: return ok(true)
|   |   |   if !self.ended: return ok(false)
|   |   |   if self.state == State.Quoted
|   |   |   |   self.line = self.quoteLine
|   |   |   |   self.column = self.quoteColumn
|   |   |   |   return self.fail(1, "the quoted field is not closed")
|   |   |   if self.state == State.Start and len(self.fields) == 0: return ok(false)
|   |   |   self.endRecord()
|   |   |   return ok(true)
|   |
|   |   // The bytes EF BB BF before the first field
|   |   [i1]skipMark(char: c) @private
|   |   |   if self.mark >= 3: return false
|   |   |   i32 byte = c->i32
|   |   |   if (self.mark == 0 and byte == 239) or (self.mark == 1 and byte == 187) or (self.mark == 2 and byte == 191)
|   |   |   |   self.mark += 1
|   |   |   |   return true
|   |   |   // It was only the start of one, so these bytes belong to the field
|   |   |   if self.mark > 0
|   |   |   |   self.put(239->char)
|   |   |   |   if self.mark > 1: self.put(187->char)
|   |   |   |   self.state = State.Plain
|   |   |   self.mark = 3
|   |   |   return false
|   |
|   |   // One byte. true: it ended a record
|   |   [result<i1>]step(char: c) @private
|   |   |   i1 lineEnd = c == '\n' or c == '\r'
|   |   |   if self.state == State.Quoted
|   |   |   |   if c == '"': self.state = State.Quote
|   |   |   |   else: self.put(c)
|   |   |   |   return self.checkSize()
|   |   |   if c == self.separator
|   |   |   |   self.endField()
|   |   |   |   return self.checkSize()
|   |   |   if lineEnd
|   |   |   |   if self.state == State.Start and len(self.fields) == 0: return ok(false)
|   |   |   |   self.endRecord()
|   |   |   |   return ok(true)
|   |   |   if c == '"'
|   |   |   |   if self.state == State.Plain: return self.fail(1, "a quote inside a field without quotes")
|   |   |   |   if self.state == State.Quote: self.put(c)
|   |   |   |   else
|   |   |   |   |   self.quoteLine = self.line
|   |   |   |   |   self.quoteColumn = self.column
|   |   |   |   self.state = State.Quoted
|   |   |   |   return self.checkSize()
|   |   |   if self.state == State.Quote: return self.fail(1, "text after the closing quote")
|   |   |   self.state = State.Plain
|   |   |   self.put(c)
|   |   |   return self.checkSize()
|   |
|   |   [void]put(char: c) @private
|   |   |   if len(self.field) < 2147483647: push(self.field, c)
|   |   |   if self.size < 2147483647: self.size += 1
|   |
|   |   // Separators count too: a record of empty fields also takes memory
|   |   [result<i1>]checkSize() @private
|   |   |   if self.size > self.maxRecord: return self.fail(2, "the record is longer than " + self.maxRecord + " bytes")
|   |   |   return ok(false)
|   |
|   |   [void]endField() @private
|   |   |   if len(self.fields) < 2147483647: push(self.fields, cstr(self.field))
|   |   |   resize(self.field, 0)
|   |   |   if self.size < 2147483647: self.size += 1
|   |   |   self.state = State.Start
|   |
|   |   [void]endRecord() @private
|   |   |   self.endField()
|   |   |   self.record = self.fields
|   |   |   self.fields = []
|   |   |   self.size = 0
|   |
|   |   [result<i1>]fail(i32: code, string: what) @private
|   |   |   self.problemCode = code
|   |   |   self.problem = "csv: line " + self.line + ", column " + self.column + ": " + what
|   |   |   return err(code, self.problem)
|
|   // One record with \n at the end, to write to a file, a socket or a response record by record. Quotes only where they are needed
|   [string]line(array<string>: fields)
|   |   return lineWith(fields, ',')
|
|   // line with another separator, for example ';' or '\t'
|   [string]lineWith(array<string>: fields, char: separator)
|   |   array<string> parts = []
|   |   for field in fields
|   |   |   string part = field
|   |   |   // A record of one empty field would look like an empty line
|   |   |   if needsQuotes(field, separator) or (len(field) == 0 and len(fields) == 1): part = "\"" + strings.join(strings.split(field, "\""), "\"\"") + "\""
|   |   |   if len(parts) < 2147483647: push(parts, part)
|   |   return strings.join(parts, cstr(separator)) + "\n"
|
|   // All records as one text
|   [string]format(array<array<string>>: records)
|   |   array<string> lines = []
|   |   for fields in records
|   |   |   if len(lines) < 2147483647: push(lines, line(fields))
|   |   return strings.join(lines, "")
|
|   [i1]needsQuotes(string: field, char: separator) @pure @private
|   |   for i in range(len(field))
|   |   |   char c = field[i]
|   |   |   if c == '"' or c == separator or c == '\n' or c == '\r': return true
|   |   |   // It could be read as a byte order mark
|   |   |   if i == 0 and c->i32 == 239: return true
|   |   return false
