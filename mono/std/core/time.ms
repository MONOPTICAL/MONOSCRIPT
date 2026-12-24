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
|   [void]sleep(u32: seconds)
|   |   unsafe
|   |   |   comptime if target.os == "linux"
|   |   |   |   libctime.sleep(seconds)
|   |   |   comptime if target.os == "windows"
|   |   |   |   libctimewin.Sleep(seconds * 1000)
