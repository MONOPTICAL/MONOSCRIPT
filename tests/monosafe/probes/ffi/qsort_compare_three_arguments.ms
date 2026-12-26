// ошибка
[extern]c("c")
|   [void]qsort(ptr<void>: base, usize: count, usize: size, ptr<void>: compare)
[i32]ascending(ptr<i32>: a, ptr<i32>: b, ptr<i32>: d)
|   unsafe
|   |   return load(d)
[i32]main()
|   array<i32> numbers = [42, 7, 19, 3]
|   unsafe
|   |   c.qsort(data(numbers), len(numbers)->usize, sizeof(i32), callback(ascending))
|   echo("" + len(numbers))
|   return 0
