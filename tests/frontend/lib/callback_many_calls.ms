// expect-output: sorted 100000
// expect-output: task sorted 20000
// Каждый вызов из C узнавал границы стека через /proc/self/maps: такой qsort шёл полминуты.
// Предел стека у каждого потока свой, поэтому то же самое проверяем в задаче
[extern]c("c")
|   [void]qsort(ptr<void>: base, usize: count, usize: size, ptr<void>: compare)

[i32]ascending(ptr<i32>: a, ptr<i32>: b)
|   unsafe
|   |   if load(a) < load(b): return -1
|   |   if load(a) > load(b): return 1
|   return 0

[i32]sorted(i32: count)
|   array<i32> numbers = []
|   for i in range(count)
|   |   push(numbers, (i * 7919) % 100003)
|   unsafe
|   |   c.qsort(data(numbers), len(numbers)->usize, 4, callback(ascending))
|   i32 good = 1
|   for i in range(count - 1)
|   |   if numbers[i] <= numbers[i + 1]: good += 1
|   return good

[i32]main()
|   echo("sorted " + sorted(100000))
|   echo("task sorted " + (wait(spawn([i32]() -> sorted(20000)))? else -1))
|   return 0
