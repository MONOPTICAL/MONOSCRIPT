// Зовёт функции из обычной библиотеки C, без переходников. Только Linux: на Windows libc другая
[extern]c("c")
|   [usize]strlen(cstr: text) @pure
|   [void]qsort(ptr<void>: base, usize: count, usize: size, ptr<void>: compare)
|   [ptr<void>]gmtime_r(ptr<i64>: seconds, ptr<Calendar>: out)

// Та же раскладка, что у struct tm в C: поля должны идти в том же порядке и быть тех же размеров
[struct]Calendar @repr(C)
|   i32 second
|   i32 minute
|   i32 hour
|   i32 day
|   i32 month              // с нуля: январь это 0
|   i32 year               // лет после 1900
|   i32 weekday
|   i32 yearday
|   i32 isSummerTime
|   i64 offset
|   ptr<char> zone

// strlen помечена @pure, поэтому и обёртка вокруг неё может быть чистой
[i32]length(string: text) @pure
|   unsafe
|   |   return c.strlen(text)->i32

// Эту функцию позовёт сам qsort. Он передаёт адреса двух элементов
[i32]ascending(ptr<i32>: a, ptr<i32>: b)
|   unsafe
|   |   if load(a) < load(b): return -1
|   |   if load(a) > load(b): return 1
|   return 0

[string]dateOf(i64: seconds)
|   Calendar calendar = Calendar()
|   i64 moment = seconds
|   unsafe
|   |   c.gmtime_r(addr(moment), addr(calendar))      // C заполняет нашу структуру
|   return "" + (calendar.year + 1900) + "-" + (calendar.month + 1) + "-" + calendar.day

[i32]main()
|   echo("strlen: " + length("hello from C"))

|   // C переставляет числа прямо в памяти нашего массива
|   array<i32> numbers = [42, 7, 19, 3]
|   unsafe
|   |   c.qsort(data(numbers), len(numbers)->usize, sizeof(i32), callback(ascending))
|   string sorted = ""
|   for n in numbers
|   |   sorted += n + " "
|   echo("qsort: " + sorted)

|   echo("gmtime_r: " + dateOf(1000000000))
|   echo("struct tm takes " + sizeof(Calendar) + " bytes")
|   return 0
