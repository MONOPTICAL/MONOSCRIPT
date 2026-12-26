// ошибка
[extern]c("c")
|   [void]qsort(ptr<void>: base, usize: count, usize: size, ptr<void>: compare)
[i32]ascending(ptr<i8>: a, ptr<i8>: b)
|   unsafe
|   |   return load(ptrAdd(a, 1))->i32 - load(b)->i32
[i32]main()
|   array<i8> numbers = [4->i8, 7->i8]
|   unsafe
|   |   c.qsort(data(numbers), len(numbers)->usize, sizeof(i8), callback(ascending))
|   echo("" + len(numbers))
|   return 0
