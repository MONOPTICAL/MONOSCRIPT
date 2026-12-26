// Log records with a level and fields. A record holds only what the caller passed and the time:
// nothing is taken from the environment, arguments or the process
use mono.core.time, mono.core.maps, mono.json

// Log records with a level and fields: log.create().info("started", {"port": "80"})
[namespace]log
|   // How important a record is, in ascending order
|   [enum]Level
|   |   Debug
|   |   Info
|   |   Warn
|   |   Error
|
|   // One record of the log. log.format gives its text
|   [struct]Record
|   |   time.Timestamp at = time.fromUnix(0)
|   |   Level level = Level.Info
|   |   string message = ""
|   |   map<string, string> fields = {}
|
|   // Not a func for the output: a call through a struct field would give every function that logs the unknown effect
|   [struct]Logger
|   |   Level level = Level.Info
|   |   array<Record> records = []       // filled by a logger from capture()
|   |   map<string, string> common = {} @private
|   |   i1 capturing = false @private
|   |
|   |   // Whether records of this level are written. Check it before preparing an expensive message
|   |   [i1]enabled(Level: level) @pure
|   |   |   return level->i32 >= self.level->i32
|   |
|   |   // A logger with the same level and output that adds these fields to every record
|   |   [Logger]with(map<string, string>: fields)
|   |   |   Logger child = Logger()
|   |   |   child.level = self.level
|   |   |   child.records = self.records
|   |   |   child.capturing = self.capturing
|   |   |   child.common = maps.merge(self.common, fields)
|   |   |   return child
|   |
|   |   // Writes a record if its level is enabled. A field with the same name replaces the one from with
|   |   [void]write(Level: level, string: message, map<string, string>: fields)
|   |   |   if !self.enabled(level): return
|   |   |   Record r = Record()
|   |   |   r.at = time.now()
|   |   |   r.level = level
|   |   |   r.message = message
|   |   |   r.fields = maps.merge(self.common, fields)
|   |   |   if self.capturing
|   |   |   |   if len(self.records) < 2147483647: push(self.records, r)
|   |   |   else: eecho(log.format(r))
|   |
|   |   // Writes a Debug record
|   |   [void]debug(string: message)
|   |   |   self.write(Level.Debug, message, {})
|   |   // Writes a Debug record with fields
|   |   [void]debug(string: message, map<string, string>: fields)
|   |   |   self.write(Level.Debug, message, fields)
|   |   // Writes an Info record
|   |   [void]info(string: message)
|   |   |   self.write(Level.Info, message, {})
|   |   // Writes an Info record with fields
|   |   [void]info(string: message, map<string, string>: fields)
|   |   |   self.write(Level.Info, message, fields)
|   |   // Writes a Warn record
|   |   [void]warn(string: message)
|   |   |   self.write(Level.Warn, message, {})
|   |   // Writes a Warn record with fields
|   |   [void]warn(string: message, map<string, string>: fields)
|   |   |   self.write(Level.Warn, message, fields)
|   |   // Writes an Error record
|   |   [void]error(string: message)
|   |   |   self.write(Level.Error, message, {})
|   |   // Writes an Error record with fields
|   |   [void]error(string: message, map<string, string>: fields)
|   |   |   self.write(Level.Error, message, fields)
|
|   // Writes to stderr, Info and above
|   [Logger]create()
|   |   return Logger()
|
|   // Writes to stderr, this level and above
|   [Logger]create(Level: level)
|   |   Logger logger = Logger()
|   |   logger.level = level
|   |   return logger
|
|   // For tests: writes nothing, keeps every record in logger.records
|   [Logger]capture()
|   |   Logger logger = create(Level.Debug)
|   |   logger.capturing = true
|   |   return logger
|
|   // One line: time=... level=INFO msg="..." key=value
|   [string]format(Record: r)
|   |   string line = "time=" + (r.at.rfc3339(3)? else "invalid") + " level=" + levelName(r.level) + " msg=" + quoted(r.message)
|   |   for key in r.fields
|   |   |   line += " " + quoted(key) + "=" + quoted(r.fields[key])
|   |   return line
|
|   // The level as it is written in a record: "DEBUG", "INFO", "WARN" or "ERROR"
|   [string]levelName(Level: level) @pure
|   |   match level
|   |   |   Level.Debug: return "DEBUG"
|   |   |   Level.Info: return "INFO"
|   |   |   Level.Warn: return "WARN"
|   |   |   else: return "ERROR"
|
|   // Text goes as is while it cannot be confused with the rest of the line, otherwise as a JSON string.
|   // A newline is always escaped, so foreign text cannot start a new record
|   [string]quoted(string: text) @private
|   |   i1 plain = len(text) > 0
|   |   for c in text
|   |   |   if c->i32 <= 32 or c->i32 == 127 or c == '"' or c == '=' or c == '\\': plain = false
|   |   if plain: return text
|   |   return json.quote(text)
