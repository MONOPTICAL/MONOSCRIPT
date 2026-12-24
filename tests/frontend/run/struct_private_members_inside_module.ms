// expect-output: 3 5 late
// В своём модуле @private поле и метод видны как обычные
[struct]Counter
|   i32 count = 1 @private
|   late string name @private
|   array<i32> seen = [1, 2] @private
|   [void]add(i32: n) @private
|   |   self.count += n
[void]main()
|   Counter c = Counter()
|   c.add(2)
|   c.name = "late"
|   push(c.seen, 5)
|   echo(cstr(c.count) + " " + cstr(c.seen[2]) + " " + c.name)
