use mono.fmt

// struct tm from the C library. The real layout differs between glibc and the Windows CRT.
[struct]tm @repr(C)
|   i32 tm_sec /* Seconds          [0, 60] */
|   i32 tm_min /* Minutes          [0, 59] */
|   i32 tm_hour /* Hours            [0, 23] */
|   i32 tm_mday /* Day of the month [1, 31] */
|   i32 tm_mon /* Month           [0, 11] */
|   i32 tm_year /* Years since 1900 */
|   i32 tm_wday /* Day of the week  [0, 6] */
|   i32 tm_yday /* Day of the year  [0, 365] */
|   i32 tm_isdst /* Daylight Saving Time flag */
|   comptime if target.os == "linux"
|   |   i64 tm_gmtoff /* Seconds East of UTC, a C long in glibc */
|   |   ptr<char> tm_zone /* Timezone abbreviation */

comptime if target.os == "linux"
|   [extern]libctime("c")
|   |   [i64]time(ptr<i64>: tloc) @effects(time.read)
|   |   [ptr<tm>]localtime_r(ptr<i64>: timer, ptr<tm>: output) @effects(time.read)
|   |   [ptr<tm>]gmtime_r(ptr<i64>: timer, ptr<tm>: output) @pure
|   |   [usize]strftime(ptr<char>: s, usize: max, cstr: format, ptr<tm>: tm) @pure
|   |   [u32]sleep(u32: seconds) @effects(time.read)
comptime if target.os == "windows"
|   // The Windows CRT only exports the 64-bit names; time and localtime are inline wrappers in its headers
|   [extern]libctime("ucrtbase")
|   |   [i64]_time64(ptr<i64>: tloc) @effects(time.read)
|   |   [i32]_localtime64_s(ptr<tm>: output, ptr<i64>: timer) @effects(time.read)
|   |   [i32]_gmtime64_s(ptr<tm>: output, ptr<i64>: timer) @pure
|   |   [usize]strftime(ptr<char>: s, usize: max, cstr: format, ptr<tm>: tm) @pure
|   [extern]libctimewin("kernel32")
|   |   [void]Sleep(u32: milliseconds) @effects(time.read)

// Formats the current time. The _r and _s variants fill our own tm, so tasks do not share a buffer.
[result<string>]ms_time_format(string: format, i1: utc) @private
|   tm parts = tm()
|   unsafe
|   |   array<char> buffer = make<char>(64)
|   |   comptime if target.os == "linux"
|   |   |   i64 t = libctime.time(null)
|   |   |   if t == -1: return err("time failed")
|   |   |   ptr<tm> filled = null
|   |   |   if utc: filled = libctime.gmtime_r(addr(t), addr(parts))
|   |   |   else: filled = libctime.localtime_r(addr(t), addr(parts))
|   |   |   if ptrNull(filled): return err("cannot convert time")
|   |   comptime if target.os == "windows"
|   |   |   i64 t = libctime._time64(null)
|   |   |   if t == -1: return err("time failed")
|   |   |   i32 code = 0
|   |   |   if utc: code = libctime._gmtime64_s(addr(parts), addr(t))
|   |   |   else: code = libctime._localtime64_s(addr(parts), addr(t))
|   |   |   if code != 0: return err(code, "cannot convert time")
|   |
|   |   const usize length = libctime.strftime(data(buffer), 64, format, addr(parts))
|   |   if length == 0: return err("cannot format time")
|   |
|   |   resize(buffer, length->i32)
|   |   return ok(cstr(buffer))

// Clocks, durations and dates. Measure intervals with monotonic, take the date and time from now
[namespace]time
|   // Local date and time, "YYYY-MM-DD HH:MM:SS"
|   [result<string>]current()
|   |   return ms_time_format("%Y-%m-%d %H:%M:%S", false)
|
|   // Local date, "YYYY-MM-DD"
|   [result<string>]date()
|   |   return ms_time_format("%Y-%m-%d", false)
|
|   // Same as current()
|   [result<string>]local()
|   |   return ms_time_format("%Y-%m-%d %H:%M:%S", false)
|
|   // UTC date and time, "YYYY-MM-DD HH:MM:SS"
|   [result<string>]utc()
|   |   return ms_time_format("%Y-%m-%d %H:%M:%S", true)
|
|   // Stops this task for so many seconds. For shorter times use sleepMillis or sleepFor
|   [void]sleep(u32: seconds)
|   |   unsafe
|   |   |   comptime if target.os == "linux"
|   |   |   |   libctime.sleep(seconds)
|   |   |   comptime if target.os == "windows"
|   |   |   |   libctimewin.Sleep(seconds * 1000)
|
|   // Length of time in nanoseconds, about 292 years at most. Arithmetic stops at the limits instead of wrapping
|   [struct]Duration
|   |   i64 nanos = 0
|   |
|   |   // Whole milliseconds, the rest is dropped
|   |   [i64]millis() @pure
|   |   |   return self.nanos / 1000000
|   |   // Seconds with a fraction
|   |   [f64]seconds() @pure
|   |   |   return self.nanos->f64 / 1000000000.0
|   |   // The sum of two durations
|   |   [Duration]operator+(Duration: other) @pure
|   |   |   return time.nanos(time.plus(self.nanos, other.nanos))
|   |   // The difference of two durations, it can be negative
|   |   [Duration]operator-(Duration: other) @pure
|   |   |   return time.nanos(time.minus(self.nanos, other.nanos))
|   |   // Whether the durations are equal
|   |   [i1]operator==(Duration: other) @pure
|   |   |   return self.nanos == other.nanos
|   |   // Whether this duration is shorter
|   |   [i1]operator<(Duration: other) @pure
|   |   |   return self.nanos < other.nanos
|   |   // Whether this duration is longer
|   |   [i1]operator>(Duration: other) @pure
|   |   |   return self.nanos > other.nanos
|
|   // A duration of n nanoseconds
|   [Duration]nanos(i64: n) @pure
|   |   Duration d = Duration()
|   |   d.nanos = n
|   |   return d
|
|   // A duration of n microseconds
|   [Duration]micros(i64: n) @pure
|   |   return nanos(scaled(n, 1000))
|
|   // A duration of n milliseconds
|   [Duration]millis(i64: n) @pure
|   |   return nanos(scaled(n, 1000000))
|
|   // A duration of n seconds
|   [Duration]seconds(i64: n) @pure
|   |   return nanos(scaled(n, 1000000000))
|
|   // A duration of n minutes
|   [Duration]minutes(i64: n) @pure
|   |   return nanos(scaled(n, 60000000000))
|
|   // A duration of n hours
|   [Duration]hours(i64: n) @pure
|   |   return nanos(scaled(n, 3600000000000))
|
|   // A point on a clock that never goes back. Only differences make sense, and only inside one process
|   [struct]Instant
|   |   i64 nanos = 0 @private
|   |
|   |   // The time from earlier to this instant, negative if earlier is in fact later
|   |   [Duration]since(Instant: earlier) @pure
|   |   |   return time.nanos(time.minus(self.nanos, earlier.nanos))
|   |   // The time from this instant until now
|   |   [Duration]elapsed()
|   |   |   return time.monotonic().since(self)
|
|   // The current instant of a clock that never goes back, for measuring time: time.monotonic(), then elapsed()
|   [Instant]monotonic()
|   |   Instant now = Instant()
|   |   now.nanos = ms_time_monotonic()
|   |   return now
|
|   // Sleeps at least this long. Zero and a negative number return at once
|   [void]sleepMillis(i64: milliseconds)
|   |   sleepFor(millis(milliseconds))
|
|   // Stops this task for at least this long. Zero and a negative duration return at once
|   [void]sleepFor(Duration: d)
|   |   if d.nanos > 0: ms_time_sleep(d.nanos)
|
|   // A moment: Unix seconds, nanoseconds after them (0..999999999) and the offset from UTC in minutes.
|   // The offset changes only how the moment is written
|   [struct]Timestamp
|   |   i64 seconds = 0
|   |   i32 nanos = 0
|   |   i32 offset = 0
|   |
|   |   // Milliseconds since 1970-01-01 UTC, the rest is dropped
|   |   [i64]unixMillis() @pure
|   |   |   i64 rest = (self.nanos / 1000000)->i64
|   |   |   // Towards zero first: the smallest i64 has no whole second below it
|   |   |   if self.seconds < 0: return time.plus(time.scaled(self.seconds + 1, 1000), rest - 1000)
|   |   |   return time.plus(time.scaled(self.seconds, 1000), rest)
|   |
|   |   // The same moment written with another offset
|   |   [Timestamp]withOffset(i32: minutes) @pure
|   |   |   if minutes < -1439 or minutes > 1439: panic("time: offset must be from -1439 to 1439 minutes")
|   |   |   return time.stamp(self.seconds, self.nanos, minutes)
|   |
|   |   // As many digits after the point as needed: none, 3, 6 or 9
|   |   [result<string>]rfc3339() @pure
|   |   |   if self.nanos == 0: return self.rfc3339(0)
|   |   |   if self.nanos % 1000000 == 0: return self.rfc3339(3)
|   |   |   if self.nanos % 1000 == 0: return self.rfc3339(6)
|   |   |   return self.rfc3339(9)
|   |
|   |   // Exactly digits after the point. The rest is dropped, not rounded, so the text is never in the future
|   |   [result<string>]rfc3339(i32: digits) @pure
|   |   |   if digits < 0 or digits > 9: panic("time: digits must be from 0 to 9")
|   |   |   if self.offset < -1439 or self.offset > 1439 or self.nanos < 0 or self.nanos > 999999999: return err(2, "timestamp field is out of range")
|   |   |   i32 shift = self.offset
|   |   |   // Years 0000 to 9999, with room for the offset
|   |   |   if self.seconds < -62167305600 or self.seconds > 253402387200: return err(2, "year is outside 0000 to 9999")
|   |   |   i64 local = self.seconds + shift * 60
|   |   |   if local < -62167219200 or local > 253402300799: return err(2, "year is outside 0000 to 9999")
|   |   |   i64 second = (local + 62167219200) % 86400
|   |   |   string text = time.dateText((local + 62167219200) / 86400) + "T" + time.two(second / 3600) + ":" + time.two(second / 60 % 60) + ":" + time.two(second % 60)
|   |   |   if digits > 0
|   |   |   |   i32 fraction = self.nanos
|   |   |   |   for i in range(9 - digits)
|   |   |   |   |   fraction = fraction / 10
|   |   |   |   text += "." + fmt.zeros(cstr(fraction), digits)
|   |   |   if shift == 0: return ok(text + "Z")
|   |   |   string sign = "+"
|   |   |   if shift < 0
|   |   |   |   sign = "-"
|   |   |   |   shift = -shift
|   |   |   return ok(text + sign + time.two((shift / 60)->i64) + ":" + time.two((shift % 60)->i64))
|
|   // The wall clock, in UTC. It can jump, measure intervals with monotonic()
|   [Timestamp]now()
|   |   return fromNanos(ms_time_wall())
|
|   // The moment so many seconds after 1970-01-01 UTC. Can be negative
|   [Timestamp]fromUnix(i64: seconds) @pure
|   |   return stamp(seconds, 0, 0)
|
|   // The moment so many milliseconds after 1970-01-01 UTC. Can be negative
|   [Timestamp]fromUnixMillis(i64: milliseconds) @pure
|   |   i64 seconds = milliseconds / 1000
|   |   i64 rest = milliseconds % 1000
|   |   if rest < 0
|   |   |   seconds -= 1
|   |   |   rest += 1000
|   |   return stamp(seconds, (rest * 1000000)->i32, 0)
|
|   // Errors: 1 the text is not RFC 3339, 2 a field is out of range, for example February 30
|   [result<Timestamp>]parseRfc3339(string: text) @pure
|   |   i32 year = number(text, 0, 4)
|   |   i32 month = number(text, 5, 2)
|   |   i32 day = number(text, 8, 2)
|   |   i32 hour = number(text, 11, 2)
|   |   i32 minute = number(text, 14, 2)
|   |   i32 second = number(text, 17, 2)
|   |   if year < 0 or month < 0 or day < 0 or hour < 0 or minute < 0 or second < 0: return err(1, "expected an RFC 3339 time")
|   |   if !charAt(text, 4, '-') or !charAt(text, 7, '-') or !charAt(text, 13, ':') or !charAt(text, 16, ':'): return err(1, "expected an RFC 3339 time")
|   |   if !charAt(text, 10, 'T') and !charAt(text, 10, 't'): return err(1, "expected an RFC 3339 time")
|   |   i32 at = 19
|   |   i32 fraction = 0
|   |   if charAt(text, at, '.')
|   |   |   at += 1
|   |   |   i32 unit = 100000000
|   |   |   if number(text, at, 1) < 0: return err(1, "expected an RFC 3339 time")
|   |   |   while number(text, at, 1) >= 0
|   |   |   |   fraction += number(text, at, 1) * unit
|   |   |   |   unit = unit / 10
|   |   |   |   at += 1
|   |   i32 shift = 0
|   |   i32 shiftHour = 0
|   |   i32 shiftMinute = 0
|   |   if charAt(text, at, 'Z') or charAt(text, at, 'z'): at += 1
|   |   else
|   |   |   i1 west = charAt(text, at, '-')
|   |   |   shiftHour = number(text, at + 1, 2)
|   |   |   shiftMinute = number(text, at + 4, 2)
|   |   |   if (!west and !charAt(text, at, '+')) or shiftHour < 0 or shiftMinute < 0 or !charAt(text, at + 3, ':'): return err(1, "expected Z or an offset such as +03:00")
|   |   |   shift = shiftHour * 60 + shiftMinute
|   |   |   if west: shift = -shift
|   |   |   at += 6
|   |   if at != len(text): return err(1, "unexpected text after the time")
|   |   if month < 1 or month > 12: return err(2, "month is out of range")
|   |   if day < 1 or day > daysIn(year, month): return err(2, "day is out of range")
|   |   if hour > 23 or minute > 59 or second > 59: return err(2, "time of day is out of range")
|   |   if shiftHour > 23 or shiftMinute > 59: return err(2, "offset is out of range")
|   |   i64 seconds = daysBefore(year, month) + day - 1
|   |   seconds = seconds * 86400 + hour * 3600 + minute * 60 + second - 62167219200
|   |   return ok(stamp(seconds - shift * 60, fraction, shift))
|
|   [Timestamp]fromNanos(i64: nanos) @pure @private
|   |   i64 seconds = nanos / 1000000000
|   |   i64 rest = nanos % 1000000000
|   |   if rest < 0
|   |   |   seconds -= 1
|   |   |   rest += 1000000000
|   |   return stamp(seconds, rest->i32, 0)
|
|   [Timestamp]stamp(i64: seconds, i32: nanos, i32: offset) @pure @private
|   |   Timestamp t = Timestamp()
|   |   t.seconds = seconds
|   |   t.nanos = nanos
|   |   t.offset = offset
|   |   return t
|
|   [i1]charAt(string: text, i32: at, char: c) @pure @private
|   |   if at < 0 or at >= len(text): return false
|   |   return text[at] == c
|
|   // count digits from at, or -1
|   [i32]number(string: text, i32: at, i32: count) @pure @private
|   |   if at < 0 or count < 0 or at > len(text) - count: return -1
|   |   i32 value = 0
|   |   for i in range(at, at + count)
|   |   |   if i < 0 or i >= len(text): return -1
|   |   |   if text[i] < '0' or text[i] > '9': return -1
|   |   |   value = value * 10 + (text[i]->i32 - 48)
|   |   return value
|
|   [i1]isLeap(i32: year) @pure @private
|   |   return year % 4 == 0 and (year % 100 != 0 or year % 400 == 0)
|
|   [i32]daysIn(i32: year, i32: month) @pure @private
|   |   if month == 2
|   |   |   if isLeap(year): return 29
|   |   |   return 28
|   |   if month == 4 or month == 6 or month == 9 or month == 11: return 30
|   |   return 31
|
|   // Days from 0000-01-01 to the first day of the month
|   [i64]daysBefore(i32: year, i32: month) @pure @private
|   |   i64 days = year * 365
|   |   // Leap years before this one. Year 0 is a leap year too
|   |   if year > 0: days += (year - 1) / 4 - (year - 1) / 100 + (year - 1) / 400 + 1
|   |   for m in range(1, month)
|   |   |   days += daysIn(year, m)
|   |   return days
|
|   // YYYY-MM-DD from days since 0000-01-01
|   [string]dateText(i64: days) @pure @private
|   |   // 366 days a year at most, so the guess is never late and is off by less than 8 years
|   |   i32 year = (days / 366)->i32
|   |   while year < 9999 and daysBefore(year + 1, 1) <= days
|   |   |   year += 1
|   |   i64 rest = days - daysBefore(year, 1)
|   |   i32 month = 1
|   |   while month < 12 and rest >= daysIn(year, month)
|   |   |   rest -= daysIn(year, month)
|   |   |   month += 1
|   |   return fmt.zeros(cstr(year), 4) + "-" + two(month->i64) + "-" + two(rest + 1)
|
|   [string]two(i64: n) @pure @private
|   |   return fmt.zeros(cstr(n), 2)
|
|   [i64]plus(i64: a, i64: b) @pure @private
|   |   if b > 0 and a > 9223372036854775807 - b: return 9223372036854775807
|   |   if b < 0 and a < -9223372036854775807 - 1 - b: return -9223372036854775807 - 1
|   |   return a + b
|
|   [i64]minus(i64: a, i64: b) @pure @private
|   |   if b < 0 and a > 9223372036854775807 + b: return 9223372036854775807
|   |   if b > 0 and a < -9223372036854775807 - 1 + b: return -9223372036854775807 - 1
|   |   return a - b
|
|   // unit is positive
|   [i64]scaled(i64: n, i64: unit) @pure @private
|   |   if unit <= 0: return 0
|   |   if n > 9223372036854775807 / unit: return 9223372036854775807
|   |   if n < (-9223372036854775807 - 1) / unit: return -9223372036854775807 - 1
|   |   return n * unit
