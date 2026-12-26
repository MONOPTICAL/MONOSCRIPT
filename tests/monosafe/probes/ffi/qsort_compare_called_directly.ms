// ошибка
[extern]c("c")
|   [void]qsort(ptr<void>: base, usize: count, usize: size, ptr<void>: compare)
[i32]ascending(ptr<i32>: a, ptr<i32>: b)
|   unsafe
|   |   if load(a) < load(b): return -1
|   |   if load(a) > load(b): return 1
|   return 0
[i32]main()
|   array<i32> numbers = [42, 7, 19, 3]
|   unsafe
|   |   c.qsort(data(numbers), len(numbers)->usize, sizeof(i32), callback(ascending))
|   unsafe
|   |   echo("" + ascending(ptrAdd(data(numbers), 4), data(numbers)))
|   echo("" + len(numbers))
|   return 0
